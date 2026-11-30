/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    adc.c
  * @brief   This file provides code for the configuration
  *          of the ADC instances.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "adc.h"
#include "usart.h"

#include "PID.h"
#include "LowPassFilter.h"
#include "arm_math.h"
#include "motorrun.h"
#include "MT6701.h"
#include "fdcan.h"
#include <math.h>
#include <stdio.h>

/* ==========================================================================
 * 电流环 / 外环
 * ========================================================================== */
PID_Handle PID_Torque_d;
PID_Handle PID_Torque_q;
PID_Handle PID_Speed;
PID_Handle PID_Position;
MIT_Handle MIT;

float iA_raw, iB_raw, iC_raw;
volatile uint16_t iA_offset = 2048;
volatile uint16_t iB_offset = 2048;
volatile uint16_t iC_offset = 2048;

float Filter_I_d = 0.0f;
float Filter_I_q = 0.0f;
float bus_volt_filtered = 0.0f;
float ASENSE, BSENSE, CSENSE;
float Board_Temprature, Motor_Temprature;
extern uint16_t ADC1_REGULAR[2];

/* 控制模式由 fdcan.c 修改 */
extern uint8_t  ctrl_mode;

/* ==================== 参数辨识（模式 7）缓冲区 ==================== */
#define IDENT_MAX   2048u
#define DBG_TRACE   0        /* 1=串口输出角度/速度调试信息（10Hz） */
volatile float    ident_buf[IDENT_MAX];
volatile uint16_t ident_len    = 0;
volatile uint8_t  ident_active = 0;
/* ================================================================== */
extern float    target_position;
extern float    target_speed;

float Target_d = 0.0f;
float Target_q = 0.0f;

/* 20kHz 控制总开关：上电对齐 / 零偏标定期间必须为 0 */
volatile uint8_t foc_enable = 0;

/* 速度估计（1kHz） */
float Speed = 0.0f;
float Filter_Speed = 0.0f;

/* ==========================================================================
 * 串口波形环形缓冲
 *   ADC 中断每 DISP_DECIM 次采样写一个点：20kHz/10 = 2kHz
 *   主循环取走并用 UART-DMA 发送，中断里绝不做任何阻塞操作
 * ========================================================================== */
#define DISP_DECIM      20          /* 20kHz/20 = 1kHz，8 通道时带宽够用 */
#define DISP_BUF_LEN    128
#define DISP_CH         8          /* iA,iB,iC,id,iq (mA), du,dv,dw (千分比) */

static volatile int16_t  s_disp_buf[DISP_BUF_LEN][DISP_CH];
static volatile uint16_t s_disp_head = 0;
static volatile uint16_t s_disp_tail = 0;

uint16_t Disp_Pop(int16_t *dst, uint16_t max)
{
    uint16_t n = 0;

    while ((s_disp_tail != s_disp_head) && (n < max))
    {
        dst[n * DISP_CH + 0] = s_disp_buf[s_disp_tail][0];
        dst[n * DISP_CH + 1] = s_disp_buf[s_disp_tail][1];
        dst[n * DISP_CH + 2] = s_disp_buf[s_disp_tail][2];
        dst[n * DISP_CH + 3] = s_disp_buf[s_disp_tail][3];
        dst[n * DISP_CH + 4] = s_disp_buf[s_disp_tail][4];
        dst[n * DISP_CH + 5] = s_disp_buf[s_disp_tail][5];
        dst[n * DISP_CH + 6] = s_disp_buf[s_disp_tail][6];
        dst[n * DISP_CH + 7] = s_disp_buf[s_disp_tail][7];

        s_disp_tail = (uint16_t)((s_disp_tail + 1u) % DISP_BUF_LEN);
        n++;
    }
    return n;
}

static void Disp_Push(float ia, float ib, float ic, float id, float iq,
                      float du, float dv, float dw)
{
    uint16_t next = (uint16_t)((s_disp_head + 1u) % DISP_BUF_LEN);

    if (next == s_disp_tail) return;        /* 满了丢新数据，绝不阻塞 */

    s_disp_buf[s_disp_head][0] = (int16_t)(ia * 1000.0f);
    s_disp_buf[s_disp_head][1] = (int16_t)(ib * 1000.0f);
    s_disp_buf[s_disp_head][2] = (int16_t)(ic * 1000.0f);
    s_disp_buf[s_disp_head][3] = (int16_t)(id * 1000.0f);
    s_disp_buf[s_disp_head][4] = (int16_t)(iq * 1000.0f);
    s_disp_buf[s_disp_head][5] = (int16_t)(du * 1000.0f);
    s_disp_buf[s_disp_head][6] = (int16_t)(dv * 1000.0f);
    s_disp_buf[s_disp_head][7] = (int16_t)(dw * 1000.0f);

    s_disp_head = next;
}

/* ==========================================================================
 * 慢速采样（母线电压 / 温度），只能在主循环调用
 * ========================================================================== */
void Bus_Volt_Sample(void)
{
    if (HAL_ADC_PollForConversion(&hadc2, 2) == HAL_OK)
    {
        uint16_t raw = (uint16_t)HAL_ADC_GetValue(&hadc2);
        bus_volt_filtered = (float)raw * 3.3f / 4095.0f * 7.974f;  /* 原理图 R10/R12 = 34.8k/4.99k，实测 12.5V 时读数正确 */
    }
}

void Board_Temp_Sample(void)
{
    float V_Temp = (float)ADC1_REGULAR[0] * 3.3f / 4095.0f;
    float R_NTC  = 10000.0f * (V_Temp / (3.3f - V_Temp));
    float lnR    = log(R_NTC / 10000.0f);
    float inv_T  = 1.0f / 298.15f + lnR / 3950.0f;

    Board_Temprature = 1.0f / inv_T - 273.15f;
}

void Motor_Temp_Sample(void)
{
    /* 原来这里用的是 ADC1_REGULAR[2]，而缓冲区只有 2 个元素 -> 数组越界     */
    float V_Temp = (float)ADC1_REGULAR[1] * 3.3f / 4095.0f;
    float R_NTC  = 10000.0f * (V_Temp / (3.3f - V_Temp));
    float lnR    = log(R_NTC / 10000.0f);
    float inv_T  = 1.0f / 298.15f + lnR / 3950.0f;

    Motor_Temprature = 1.0f / inv_T - 273.15f;
}

/* ==========================================================================
 * 电流零偏标定
 *   调用前 DRV8323 的 CAL 引脚必须已拉高（输出被强制到 VREF/2）。
 *   这里临时屏蔽 JEOS 中断，每次等待一次完整的注入转换，保证读到的是新数据，
 *   而不是像原来那样把同一个寄存器值重复累加 1024 次。
 * ========================================================================== */
void ADC_CurrentOffsetCalib(uint16_t n)
{
    uint32_t sa = 0, sb = 0, sc = 0;
    uint16_t i;

    __HAL_ADC_DISABLE_IT(&hadc1, ADC_IT_JEOS);
    HAL_NVIC_ClearPendingIRQ(ADC1_2_IRQn);      /* 清掉已经挂起的那一次 */
    __HAL_ADC_CLEAR_FLAG(&hadc1, ADC_FLAG_JEOS);

    for (i = 0; i < n; i++)
    {
        uint32_t timeout = 0;

        __HAL_ADC_CLEAR_FLAG(&hadc1, ADC_FLAG_JEOS);
        while (__HAL_ADC_GET_FLAG(&hadc1, ADC_FLAG_JEOS) == 0)
        {
            if (++timeout > 20000u) break;      /* 没有触发时不要死等 */
        }

        sa += HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_1);
        sb += HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_2);
        sc += HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_3);
    }

    if (i > 0)
    {
        iA_offset = (uint16_t)(sa / i);
        iB_offset = (uint16_t)(sb / i);
        iC_offset = (uint16_t)(sc / i);
    }

    __HAL_ADC_ENABLE_IT(&hadc1, ADC_IT_JEOS);
}

/* ==========================================================================
 * 1kHz 外环
 * ========================================================================== */
#define CTRL_DIV        20          /* 20kHz / 20 = 1kHz */
#define SPEED_ALPHA     0.25f
/* 外环力矩给定低通：实测位置环在 947Hz(1kHz 采样) 处有离散振荡，
 * alpha=0.4 @1kHz -> 截止约 100Hz，对这个频点约 -20dB。        */
#define OUTER_IQ_ALPHA  0.4f

static uint16_t s_ctrl_div = 0;
static uint16_t s_disp_div = 0;
static uint8_t  s_oc_cnt = 0;
static uint16_t s_enc_div = 0;
static uint8_t  s_speed_init = 1;
static float    s_last_encoder_angle = 0.0f;

static void Motor_OuterLoop(void)
{
    float d_angle;
    float iq_ref = 0.0f;

    /* ---- 1kHz 速度估计（编码器 14bit，1ms 内 1 个 LSB = 0.38rad/s） ---- */
    if (s_speed_init)
    {
        s_speed_init = 0;
        s_last_encoder_angle = Encoder_Angle;
    }
    d_angle = Diff_Indentify(Encoder_Angle - s_last_encoder_angle, 6.28318531f);
    s_last_encoder_angle = Encoder_Angle;

    Speed = d_angle / 0.001f;
    Filter_Speed = Low_Pass_Filter(Speed, Filter_Speed, SPEED_ALPHA);

#if DBG_TRACE
  {
    static uint16_t s_dbg = 0;
    if (++s_dbg >= 100u)
    {
      s_dbg = 0;
      printf("@P=%.2f T=%.2f S=%.2f Id=%.2f Iq=%.2f\r\n",
             Motor_Angle, target_position, Filter_Speed, FOC.Id, FOC.Iq);
    }
  }
#endif

    /* ---- 开环 / 闭环切换（ctrl_mode 可能被 CAN 在线修改）---- */
    if (ctrl_mode == 5)
    {
        if (FOC.Mode != 1u)
        {
            FOC_SetOpenLoop(FOC.OlFreqHz, FOC.OlVoltPu);
        }
        return;                     /* 开环电压由 FOC_Update 内部生成 */
    }
    if (FOC.Mode != 0u)
    {
        FOC_SetClosedLoop();        /* 切回电流闭环，清掉开环期间无效的积分 */
    }

    /* ---- 外环：输出 iq 给定 ---- */
    /* ---- 串口指令执行：SPEED:xx / POSITION:xx / TORQUE:xx ---- */
    if (CMD.CMD_Type != CMD_NONE)
    {
        if (CMD.CMD_Type == CMD_SPEED)    { ctrl_mode = 2; target_speed    = CMD.Target; }
        if (CMD.CMD_Type == CMD_POSITION) { ctrl_mode = 1; target_position = CMD.Target; }
        if (CMD.CMD_Type == CMD_TORQUE)   { ctrl_mode = 4; Target_q        = CMD.Target; }
        PWM_Enable();          /* 模式0 会关掉 MOE，这里必须重新打开 */
        CMD.CMD_Type = CMD_NONE;
    }

    switch (ctrl_mode)
    {
        case 1:     /* 位置模式：位置误差直接给电流（P + 阻尼 + 摩擦补偿） */
            {
                float err_deg = target_position - Motor_Angle;
                if (fabsf(err_deg) < 2.0f)
                {
                    iq_ref = 0.0f;                                  /* 死区 */
                }
                else
                {
                    iq_ref = 0.0060f * err_deg                      /* A / 度 */
                           - 0.020f  * Filter_Speed;                /* 速度阻尼 */
                    if (err_deg > 0.0f) iq_ref += 0.045f;           /* 静摩擦 */
                    else                iq_ref -= 0.045f;
                }
                if (iq_ref >  0.60f) iq_ref =  0.60f;
                if (iq_ref < -0.60f) iq_ref = -0.60f;
            }
            break;

        case 2:     /* 速度模式 */
            iq_ref = Speed_Loop(&PID_Speed, target_speed, Filter_Speed);
            if (target_speed > 0.05f)       iq_ref += 0.050f;
            else if (target_speed < -0.05f) iq_ref -= 0.050f;
            break;

        case 3:     /* MIT 模式 */
            iq_ref = MIT_Calculate(&MIT,
                                   target_position - Motor_Angle,
                                   target_speed - Filter_Speed);
            break;

        case 4:     /* 转矩 / 电流模式：Target_q 直接就是 iq 给定(A) */
            iq_ref = Target_q;
            break;

        case 5:     /* 开环电压，FOC_Update 内部处理 */
            iq_ref = 0.0f;
            break;

        case 6:     /* 正弦位置跟随：给关节一个慢速摆动，用来看闭环波形 */
            {
                static float    s_pos0 = 0.0f;
                static uint8_t  s_init = 1;
                static uint32_t s_k = 0;
                float ref;
                float speed_ref;

                if (s_init) { s_init = 0; s_pos0 = Motor_Angle; }

                ref = s_pos0 + 25.0f * arm_sin_f32(6.28318531f * 1.0f * ((float)s_k * 0.001f));
                s_k++;

                speed_ref = Position_Loop(&PID_Position, ref, Motor_Angle) * 0.0174533f;
                iq_ref    = Speed_Loop(&PID_Speed, speed_ref, Filter_Speed);
            }
            break;

        default:    /* 0：停机（关断六路输出，自由停车） */
            iq_ref = 0.0f;
            FOC_Stop();         /* 清积分 + 关 MOE，避免坐标错误时灌电流发热 */
            break;
    }

    FOC_SetIdq(Target_d, iq_ref);

}

/* ==========================================================================
 * 20kHz 电流环中断：本工程全部实时控制都在这里完成
 *   时间基准 = TIM1 的 OC4 -> TRGO，落在计数器峰值(三相下管同时导通)前 0.9us
 * ========================================================================== */
void HAL_ADCEx_InjectedConvCpltCallback(ADC_HandleTypeDef* hadc)
{
    uint16_t r1, r2, r3;

    if(hadc->Instance != ADC1) return;

    /* 三相电流：三个通道在同一次注入序列里连续转换，彼此间隔约 0.3us，
       相对 50us 的 PWM 周期可以认为在同一时刻采样                          */
    r1 = HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_1);
    r2 = HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_2);
    r3 = HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_3);

    iA_raw = (float)((int32_t)r1 - (int32_t)iA_offset) * ADC_AMP_PER_LSB;
    iB_raw = (float)((int32_t)r2 - (int32_t)iB_offset) * ADC_AMP_PER_LSB;
    iC_raw = (float)((int32_t)r3 - (int32_t)iC_offset) * ADC_AMP_PER_LSB;

    /* ==== 参数辨识：20kHz 原始采样捕获（见 Ident_Run）==== */
    if (ident_active && (ident_len < IDENT_MAX))
    {
        ident_buf[ident_len++] = iA_raw;
    }


    /* 编码器：每 2 次中断读一次(10kHz)，阻塞约 6us，必须在 foc_enable 判断之前
       执行，否则对齐阶段拿不到角度。                                        */
    if ((s_enc_div++ & 1u) == 0u)
    {
        (void)Encoder_Read();
    }

    if (!foc_enable) return;

    /* ---- 软件过流保护（DRV8323 的硬件 OCP 之外再兜一层） ---- */
    if ((fabsf(iA_raw) > I_MAX_A) || (fabsf(iB_raw) > I_MAX_A) || (fabsf(iC_raw) > I_MAX_A))
    {
        if (++s_oc_cnt > 3u)
        {
            foc_enable = 0;
            FOC_Stop();
            return;
        }
    }
    else
    {
        s_oc_cnt = 0;
    }

    /* ---- 1kHz 外环 ---- */
    if (++s_ctrl_div >= CTRL_DIV)
    {
        s_ctrl_div = 0;
        Motor_OuterLoop();
    }

    /* ---- 20kHz 电流环 + SVPWM ---- */
    FOC_Update(iA_raw, iB_raw, iC_raw, Elec_Angle);

    /* ---- 波形数据（2kHz） ---- */
    if (++s_disp_div >= DISP_DECIM)
    {
        s_disp_div = 0;
        Disp_Push(iA_raw, iB_raw, iC_raw, FOC.Id, FOC.Iq, FOC.Du, FOC.Dv, FOC.Dw);
    }
}

/* USER CODE END 0 */

ADC_HandleTypeDef hadc1;
ADC_HandleTypeDef hadc2;
DMA_HandleTypeDef hdma_adc1;

/* ADC1 init function */
void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_MultiModeTypeDef multimode = {0};
  ADC_ChannelConfTypeDef sConfig = {0};
  ADC_InjectionConfTypeDef sConfigInjected = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.GainCompensation = 0;
  hadc1.Init.ScanConvMode = ADC_SCAN_ENABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc1.Init.LowPowerAutoWait = DISABLE;
  hadc1.Init.ContinuousConvMode = ENABLE;
  hadc1.Init.NbrOfConversion = 2;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  hadc1.Init.OversamplingMode = DISABLE;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure the ADC multi-mode
  */
  multimode.Mode = ADC_MODE_INDEPENDENT;
  if (HAL_ADCEx_MultiModeConfigChannel(&hadc1, &multimode) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_12;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_47CYCLES_5;
  sConfig.SingleDiff = ADC_SINGLE_ENDED;
  sConfig.OffsetNumber = ADC_OFFSET_NONE;
  sConfig.Offset = 0;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_15;
  sConfig.Rank = ADC_REGULAR_RANK_2;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Injected Channel
  */
  sConfigInjected.InjectedChannel = ADC_CHANNEL_1;
  sConfigInjected.InjectedRank = ADC_INJECTED_RANK_1;
  sConfigInjected.InjectedSamplingTime = ADC_SAMPLETIME_12CYCLES_5;
  sConfigInjected.InjectedSingleDiff = ADC_SINGLE_ENDED;
  sConfigInjected.InjectedOffsetNumber = ADC_OFFSET_NONE;
  sConfigInjected.InjectedOffset = 0;
  sConfigInjected.InjectedNbrOfConversion = 3;
  sConfigInjected.InjectedDiscontinuousConvMode = DISABLE;
  sConfigInjected.AutoInjectedConv = DISABLE;
  sConfigInjected.QueueInjectedContext = DISABLE;
  sConfigInjected.ExternalTrigInjecConv = ADC_EXTERNALTRIGINJEC_T1_TRGO;
  sConfigInjected.ExternalTrigInjecConvEdge = ADC_EXTERNALTRIGINJECCONV_EDGE_FALLING;
  sConfigInjected.InjecOversamplingMode = DISABLE;
  sConfigInjected.InjecOversampling.Ratio = ADC_OVERSAMPLING_RATIO_16;
  sConfigInjected.InjecOversampling.RightBitShift = ADC_RIGHTBITSHIFT_NONE;
  if (HAL_ADCEx_InjectedConfigChannel(&hadc1, &sConfigInjected) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Injected Channel
  */
  sConfigInjected.InjectedChannel = ADC_CHANNEL_2;
  sConfigInjected.InjectedRank = ADC_INJECTED_RANK_2;
  if (HAL_ADCEx_InjectedConfigChannel(&hadc1, &sConfigInjected) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Injected Channel
  */
  sConfigInjected.InjectedChannel = ADC_CHANNEL_3;
  sConfigInjected.InjectedRank = ADC_INJECTED_RANK_3;
  if (HAL_ADCEx_InjectedConfigChannel(&hadc1, &sConfigInjected) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}
/* ADC2 init function */
void MX_ADC2_Init(void)
{

  /* USER CODE BEGIN ADC2_Init 0 */

  /* USER CODE END ADC2_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC2_Init 1 */

  /* USER CODE END ADC2_Init 1 */

  /** Common config
  */
  hadc2.Instance = ADC2;
  hadc2.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc2.Init.Resolution = ADC_RESOLUTION_12B;
  hadc2.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc2.Init.GainCompensation = 0;
  hadc2.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc2.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc2.Init.LowPowerAutoWait = DISABLE;
  hadc2.Init.ContinuousConvMode = ENABLE;
  hadc2.Init.NbrOfConversion = 1;
  hadc2.Init.DiscontinuousConvMode = DISABLE;
  hadc2.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc2.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc2.Init.DMAContinuousRequests = DISABLE;
  hadc2.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  hadc2.Init.OversamplingMode = DISABLE;
  if (HAL_ADC_Init(&hadc2) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_12;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_6CYCLES_5;
  sConfig.SingleDiff = ADC_SINGLE_ENDED;
  sConfig.OffsetNumber = ADC_OFFSET_NONE;
  sConfig.Offset = 0;
  if (HAL_ADC_ConfigChannel(&hadc2, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC2_Init 2 */

  /* USER CODE END ADC2_Init 2 */

}

static uint32_t HAL_RCC_ADC12_CLK_ENABLED=0;

void HAL_ADC_MspInit(ADC_HandleTypeDef* adcHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};
  if(adcHandle->Instance==ADC1)
  {
  /* USER CODE BEGIN ADC1_MspInit 0 */

  /* USER CODE END ADC1_MspInit 0 */

  /** Initializes the peripherals clocks
  */
    PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC12;
    PeriphClkInit.Adc12ClockSelection = RCC_ADC12CLKSOURCE_SYSCLK;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
    {
      Error_Handler();
    }

    /* ADC1 clock enable */
    HAL_RCC_ADC12_CLK_ENABLED++;
    if(HAL_RCC_ADC12_CLK_ENABLED==1){
      __HAL_RCC_ADC12_CLK_ENABLE();
    }

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    /**ADC1 GPIO Configuration
    PA0     ------> ADC1_IN1
    PA1     ------> ADC1_IN2
    PA2     ------> ADC1_IN3
    PB0     ------> ADC1_IN15
    PB1     ------> ADC1_IN12
    */
    GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* ADC1 DMA Init */
    /* ADC1 Init */
    hdma_adc1.Instance = DMA1_Channel3;
    hdma_adc1.Init.Request = DMA_REQUEST_ADC1;
    hdma_adc1.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_adc1.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_adc1.Init.MemInc = DMA_MINC_ENABLE;
    hdma_adc1.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    hdma_adc1.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    hdma_adc1.Init.Mode = DMA_NORMAL;
    hdma_adc1.Init.Priority = DMA_PRIORITY_LOW;
    if (HAL_DMA_Init(&hdma_adc1) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(adcHandle,DMA_Handle,hdma_adc1);

    /* ADC1 interrupt Init */
    HAL_NVIC_SetPriority(ADC1_2_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(ADC1_2_IRQn);
  /* USER CODE BEGIN ADC1_MspInit 1 */

  /* USER CODE END ADC1_MspInit 1 */
  }
  else if(adcHandle->Instance==ADC2)
  {
  /* USER CODE BEGIN ADC2_MspInit 0 */

  /* USER CODE END ADC2_MspInit 0 */

  /** Initializes the peripherals clocks
  */
    PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC12;
    PeriphClkInit.Adc12ClockSelection = RCC_ADC12CLKSOURCE_SYSCLK;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
    {
      Error_Handler();
    }

    /* ADC2 clock enable */
    HAL_RCC_ADC12_CLK_ENABLED++;
    if(HAL_RCC_ADC12_CLK_ENABLED==1){
      __HAL_RCC_ADC12_CLK_ENABLE();
    }

    __HAL_RCC_GPIOB_CLK_ENABLE();
    /**ADC2 GPIO Configuration
    PB2     ------> ADC2_IN12
    */
    GPIO_InitStruct.Pin = GPIO_PIN_2;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* ADC2 interrupt Init */
    HAL_NVIC_SetPriority(ADC1_2_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(ADC1_2_IRQn);
  /* USER CODE BEGIN ADC2_MspInit 1 */

  /* USER CODE END ADC2_MspInit 1 */
  }
}

void HAL_ADC_MspDeInit(ADC_HandleTypeDef* adcHandle)
{

  if(adcHandle->Instance==ADC1)
  {
  /* USER CODE BEGIN ADC1_MspDeInit 0 */

  /* USER CODE END ADC1_MspDeInit 0 */
    /* Peripheral clock disable */
    HAL_RCC_ADC12_CLK_ENABLED--;
    if(HAL_RCC_ADC12_CLK_ENABLED==0){
      __HAL_RCC_ADC12_CLK_DISABLE();
    }

    /**ADC1 GPIO Configuration
    PA0     ------> ADC1_IN1
    PA1     ------> ADC1_IN2
    PA2     ------> ADC1_IN3
    PB0     ------> ADC1_IN15
    PB1     ------> ADC1_IN12
    */
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2);

    HAL_GPIO_DeInit(GPIOB, GPIO_PIN_0|GPIO_PIN_1);

    /* ADC1 DMA DeInit */
    HAL_DMA_DeInit(adcHandle->DMA_Handle);

    /* ADC1 interrupt Deinit */
  /* USER CODE BEGIN ADC1:ADC1_2_IRQn disable */
    /**
    * Uncomment the line below to disable the "ADC1_2_IRQn" interrupt
    * Be aware, disabling shared interrupt may affect other IPs
    */
    /* HAL_NVIC_DisableIRQ(ADC1_2_IRQn); */
  /* USER CODE END ADC1:ADC1_2_IRQn disable */

  /* USER CODE BEGIN ADC1_MspDeInit 1 */

  /* USER CODE END ADC1_MspDeInit 1 */
  }
  else if(adcHandle->Instance==ADC2)
  {
  /* USER CODE BEGIN ADC2_MspDeInit 0 */

  /* USER CODE END ADC2_MspDeInit 0 */
    /* Peripheral clock disable */
    HAL_RCC_ADC12_CLK_ENABLED--;
    if(HAL_RCC_ADC12_CLK_ENABLED==0){
      __HAL_RCC_ADC12_CLK_DISABLE();
    }

    /**ADC2 GPIO Configuration
    PB2     ------> ADC2_IN12
    */
    HAL_GPIO_DeInit(GPIOB, GPIO_PIN_2);

    /* ADC2 interrupt Deinit */
  /* USER CODE BEGIN ADC2:ADC1_2_IRQn disable */
    /**
    * Uncomment the line below to disable the "ADC1_2_IRQn" interrupt
    * Be aware, disabling shared interrupt may affect other IPs
    */
    /* HAL_NVIC_DisableIRQ(ADC1_2_IRQn); */
  /* USER CODE END ADC2:ADC1_2_IRQn disable */

  /* USER CODE BEGIN ADC2_MspDeInit 1 */

  /* USER CODE END ADC2_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

/* ========================================================================== */
/*  参数辨识（模式 7）                                                         */
/*  1) 电压矢量固定在 α 轴，转子被吸住后不动（无转矩）                          */
/*  2) 记录稳态电流 -> R = V / I                                               */
/*  3) 阶跃电压，20kHz 采集上升沿 -> 时间常数 τ -> L = R * τ                    */
/*  全过程电流上限约 0.3~0.4A，结束后 PWM 关闭                                */
/* ========================================================================== */
void Ident_Run(void)
{
    float du, dv, dw;
    float vbus, v_al, v_step, vpu;
    float sum, i_align, i_steady, r_pre, tau, R, L;
    uint32_t i;
    uint16_t n, idx63 = 0;

    foc_enable = 0;                     /* 中断只采样，不控制 */

    vbus = FOC.Vbus;
    if (vbus < 6.0f)
    {
        printf("\r\n[IDENT] ABORT: Vbus %.2fV\r\n", vbus);
        return;
    }

    /* ---- 1) 对齐 ---- */
    vpu = 0.020f;                       /* 约 0.25V */
    v_al = vpu * vbus;
    SVPWM_Set_Duty(vpu, 0.0f, 0.0f, &du, &dv, &dw);
    PWM_Set_Compare(du, dv, dw);
    HAL_Delay(1500);

    /* ---- 2) 对齐后的稳态电流 ---- */
    ident_len = 0; ident_active = 1;
    HAL_Delay(30);
    ident_active = 0;
    n = ident_len;
    sum = 0.0f;
    for (i = 0; i < n; i++) sum += ident_buf[i];
    i_align = (n > 0) ? (sum / (float)n) : 0.0f;

    printf("\r\n[IDENT] Vbus=%.2fV align V=%.3fV I=%.4fA n=%u\r\n",
           vbus, v_al, i_align, (unsigned)n);

    if ((fabsf(i_align) < 0.005f) || (fabsf(i_align) > 0.40f))
    {
        PWM_Set_Compare(0.5f, 0.5f, 0.5f);
        FOC_Stop();
        printf("[IDENT] ABORT: align current out of range\r\n");
        return;
    }

    /* ---- 3) 按初测电阻选阶跃电压（目标 0.30A，范围 0.5~1.2V）---- */
    r_pre  = v_al / fabsf(i_align);
    v_step = 0.30f * r_pre;
    if (v_step < 0.50f) v_step = 0.50f;
    if (v_step > 1.20f) v_step = 1.20f;
    vpu = v_step / vbus;

    printf("[IDENT] R_pre=%.3f ohm -> Vstep=%.3fV (pu=%.4f)\r\n", r_pre, v_step, vpu);

    /* ---- 4) 阶跃 + 采集 30ms @20kHz ---- */
    ident_len = 0; ident_active = 1;
    SVPWM_Set_Duty(vpu, 0.0f, 0.0f, &du, &dv, &dw);
    PWM_Set_Compare(du, dv, dw);
    HAL_Delay(30);
    ident_active = 0;

    /* ---- 5) 关输出 ---- */
    PWM_Set_Compare(0.5f, 0.5f, 0.5f);
    FOC_Stop();

    n = ident_len;
    if (n < 400u)
    {
        printf("[IDENT] ABORT: samples=%u\r\n", (unsigned)n);
        return;
    }

    /* ---- 6) 稳态电流（最后 200 点 = 10ms）---- */
    sum = 0.0f;
    for (i = (uint32_t)n - 200u; i < n; i++) sum += ident_buf[i];
    i_steady = sum / 200.0f;

    if (fabsf(i_steady) < 0.02f)
    {
        printf("[IDENT] ABORT: Isteady=%.4fA\r\n", i_steady);
        return;
    }

    R = v_step / fabsf(i_steady);

    /* ---- 7) 63.2% 上升时间 -> τ -> L ---- */
    {
        float thr = 0.632f * fabsf(i_steady);
        for (i = 0; i < n; i++)
        {
            if (fabsf(ident_buf[i]) >= thr) { idx63 = (uint16_t)i; break; }
        }
    }
    /* 线性插值，把 50us 的采样分辨率细化到微秒级 */
    if ((idx63 > 0u) && (idx63 < n))
    {
        float y0 = fabsf(ident_buf[idx63 - 1]);
        float y1 = fabsf(ident_buf[idx63]);
        float th = 0.632f * fabsf(i_steady);
        float frac = (y1 > y0) ? ((th - y0) / (y1 - y0)) : 0.0f;
        tau = ((float)idx63 - 1.0f + frac) * CTRL_DT;
    }
    else
    {
        tau = (float)idx63 * CTRL_DT;
    }
    L   = R * tau;

    printf("[IDENT] RESULT: R=%.3f ohm  tau=%.3f ms  L=%.2f mH  (Isteady=%.4fA, %u pts)\r\n",
           R, tau * 1000.0f, L * 1000.0f, i_steady, (unsigned)n);
    printf("[IDENT] 当前固件用的是 MOTOR_R_OHM=%.2f  MOTOR_L_H=%.4f\r\n",
           (float)MOTOR_R_OHM, (float)MOTOR_L_H);
}
