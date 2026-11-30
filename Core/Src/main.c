/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "fdcan.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "mt6701.h"
#include "MotorRun.h"
#include "pid.h"
#include "drv8323.h"
#include "led.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
uint16_t ADC1_REGULAR[2]={0};

extern float iA_raw;
extern float iB_raw;
extern float iC_raw;
extern volatile uint8_t foc_enable;
extern float Filter_Speed;

extern PID_Handle PID_Speed;
extern PID_Handle PID_Position;
extern PID_Handle PID_Torque_d;
extern PID_Handle PID_Torque_q;
extern MIT_Handle MIT;
extern float bus_volt_filtered;
extern float Target_q;
extern float target_position;
extern float target_speed;

static void Display_Task(void);

/* ==========================================================================
 * 上电默认控制模式
 *   0 = 停机
 *   1 = 位置模式      (target_position，单位：度)
 *   2 = 速度模式      (target_speed，单位：rad/s 机械角速度)
 *   3 = MIT 阻抗模式
 *   4 = 转矩/电流模式 (Target_q 直接作为 iq 给定，单位 A)
 *   5 = 开环电压 V/f  (不依赖编码器/电流反馈，用来先验证采样和 SVPWM)
 *
 * 第一次上电/改线之后，建议先用模式 5 跑：
 *   1) 三相电流波形应为平滑正弦，幅值三相基本相等、相位互差 120°
 *   2) 用钳形表/万用表核对幅值和方向，确认与串口显示一致
 *   然后再切到模式 4/2 闭环。
 * ========================================================================== */
#define DEMO_CTRL_MODE      0
#define DEMO_OL_FREQ_HZ     5.0f          /* 开环电频率(Hz) */
#define DEMO_OL_VOLT_PU     0.05f         /* 开环电压(标幺，相对 Vbus) */
#define DEMO_IQ_A           0.15f         /* 闭环电流模式下的 iq 给定(A) */
#define DEMO_SPEED_RAD_S    3.0f          /* 速度模式给定(rad/s 机械) */

/* 上电是否做 d 轴对齐：位置/速度/MIT 模式必须做；纯开环调试可以不做        */
#define RUN_ALIGN_ON_BOOT   1

/* 上电打印一行自检信息（全部用整数，MicroLIB 下也能正常显示）。
 * 打开串口助手再上电就能看到；不需要的话改成 0。                            */
#define BOOT_INFO           1

/* USER CODE END 0 */


/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_ADC2_Init();
  MX_SPI3_Init();
  MX_TIM1_Init();
  MX_USART1_UART_Init();
  MX_TIM2_Init();
  MX_FDCAN1_Init();
  /* USER CODE BEGIN 2 */

  /* 编码器先跑起来（MT6701，SPI3 + DMA 连续读取） */
  HAL_Delay(10);

  DRV8323_Init();

  /* PWM 先写 50% 占空比：三相电压为 0，再打开六路输出 */
  PWM_Set_Compare(0.5f, 0.5f, 0.5f);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_2);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_3);

  /* ADC 自校准，随后启动注入组（由 TIM1 OC4 -> TRGO 每周期触发一次） */
  HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED);
  HAL_ADCEx_Calibration_Start(&hadc2, ADC_SINGLE_ENDED);
  HAL_ADC_Start(&hadc2);

  HAL_ADCEx_InjectedStart_IT(&hadc1);

  /* 读一次母线电压，初始化 FOC（电流环增益按 Vbus 归一化） */
  Bus_Volt_Sample();
  FOC_Init(bus_volt_filtered);

  /* 三相零电流偏置：拉高 DRV8323 的 CAL 引脚，SOx 被强制到 VREF/2        */
  DRV8323_Calibrate_DC_CAL();

  /* d 轴对齐并记录编码器零点（此时 foc_enable 仍为 0，中断不会干预）     */
#if RUN_ALIGN_ON_BOOT
  /* 只有用到编码器的模式才做上电对齐；停机(0)/开环(5)不对齐，
     这样"只接 ST-Link 上电"或"上电停机"时电机完全不动。              */
  if ((DEMO_CTRL_MODE == 0) || (DEMO_CTRL_MODE == 1) || (DEMO_CTRL_MODE == 2) || (DEMO_CTRL_MODE == 3) || (DEMO_CTRL_MODE == 4) || (DEMO_CTRL_MODE == 6))
  {
    Motor_Align(0.12f, 1500);
  }
#endif

  /* 外环参数（电流环在 FOC_Init 里已按电机参数算好）
   * 速度环输出 = iq 给定(A)，位置环输出 = 速度给定(rad/s)                 */
  PID_Init(&PID_Speed,    0.02f, 0.20f, 0.0f, 0.001f,  I_MAX_A, -I_MAX_A);
  PID_Init(&PID_Position, 0.006f, 0.002f, 0.0f, 0.001f,  0.6f, -0.6f);   /* A/度，积分很小避免饱和 */
  PID_Init(&PID_Torque_d, 0.00f, 0.00f, 0.0f, CTRL_DT, I_MAX_A, -I_MAX_A);
  PID_Init(&PID_Torque_q, 0.00f, 0.00f, 0.0f, CTRL_DT, I_MAX_A, -I_MAX_A);
  MIT_Init(&MIT, 0.020f, 0.060f, 0.0f, 0.8f, -0.8f);   /* 柔和，限幅 0.8A */

#if BOOT_INFO
  /* 一句话自检：母线电压 / 三相零偏 / 编码器角 / 模式 / DRV8323 故障寄存器 */
  printf("\r\n[BOOT] Vbus=%dmV Off=%u/%u/%u Enc=%dmrad Mode=%d F1=0x%03X F2=0x%03X\r\n",
         (int)(FOC.Vbus * 1000.0f),
         (unsigned)iA_offset, (unsigned)iB_offset, (unsigned)iC_offset,
         (int)(Angle * 1000.0f),
         (int)DEMO_CTRL_MODE,
         (unsigned)DRV8323_Read(REG_STATUS1),
         (unsigned)DRV8323_Read(REG_STATUS2));
#endif

  /* 打开 20kHz 实时控制 */
  ctrl_mode = DEMO_CTRL_MODE;
  if (ctrl_mode == 5)
  {
    FOC_SetOpenLoop(DEMO_OL_FREQ_HZ, DEMO_OL_VOLT_PU);
  }
  else if (ctrl_mode == 4)
  {
    Target_q = DEMO_IQ_A;
  }
  else if (ctrl_mode == 1)
  {
    target_position = Motor_Angle;      /* 位置保持：把当前位置作为目标 */
  }
  else if (ctrl_mode == 2)
  {
    target_speed = DEMO_SPEED_RAD_S;
  }
  else if (ctrl_mode == 7)
  {
    /* 参数辨识：阻塞执行，内部已关输出，跑完停在停机状态 */
    Ident_Run();
    ctrl_mode = 0;
  }
  if (DEMO_CTRL_MODE != 7) { foc_enable = 1; }

  HAL_TIM_Base_Start_IT(&htim2);
  HAL_UART_Receive_IT(&huart1, &UART_RX_BUFFER[0], 1);

  /* USER CODE END 2 */


  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* 波形数据 -> 串口（控制环在中断里，这里阻塞发送不影响 FOC） */
    Display_Task();

    HAL_Delay(1);

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */

}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV2;
  RCC_OscInitStruct.PLL.PLLN = 85;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/* ==========================================================================
 * 串口波形输出
 *   每帧 4 个整数: iA,iB,iC,iq  (单位 mA)，默认 2kHz
 *   直接用 VOFA+ / SerialPlot / 串口示波器 打开即可看到三相电流。
 *   采样点在 ADC 中断里写入环形缓冲，主循环成块取出发送。
 *   中断里不做任何串口操作，所以上位机慢/断线都不会影响 20kHz 控制环。
 * ========================================================================== */
#define DISP_TX_SAMPLES   8
static char s_tx_buf[800];

/* 注意：本工程的 CubeMX 配置里 USART1 没有分配 DMA 通道，所以这里用阻塞发送。
 * 控制环在中断里，阻塞发送只影响主循环，不影响 FOC。
 * 如果要改成 DMA 发送，需要在 CubeMX 里给 USART1_TX 加一个 DMA 通道，
 * 然后把下面两行换成 HAL_UART_Transmit_DMA + TxCplt 回调。                 */
static void Display_Task(void)
{
  int16_t  s[DISP_TX_SAMPLES * 8];
  uint16_t n, i;
  uint16_t len = 0;

  n = Disp_Pop(s, DISP_TX_SAMPLES);
  if (n == 0) return;

  for (i = 0; i < n; i++)
  {
    len += (uint16_t)sprintf(&s_tx_buf[len],
                              "%d,%d,%d,%d,%d,%d,%d,%d\r\n",
                              s[i * 8 + 0], s[i * 8 + 1], s[i * 8 + 2], s[i * 8 + 3],
                              s[i * 8 + 4], s[i * 8 + 5], s[i * 8 + 6], s[i * 8 + 7]);
  }

  HAL_UART_Transmit(&huart1, (uint8_t *)s_tx_buf, len, 10);
}
/* USER CODE END 4 */


/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
