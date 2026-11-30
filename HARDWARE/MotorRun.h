#ifndef  __MOTORRUN_H__
#define __MOTORRUN_H__

#include <stdint.h>

/* ==========================================================================
 * 1. 功率级 / 电流采样链参数
 * ========================================================================== */
#define R_SHUNT_OHM        0.005f        /* 低边采样电阻 5 mOhm                  */
#define CSA_GAIN           20.0f         /* DRV8323 电流运放增益 20 V/V          */
#define ADC_VREF           3.3f          /* ADC 参考电压                          */
#define ADC_FULL_SCALE     4095.0f       /* 12bit 满量程                          */
#define VBUS_NOMINAL_V     24.0f         /* 额定母线电压(V)，上电时用实测值覆盖   */

/* 1 个 ADC LSB 对应的电流(A)： 3.3/(4095*(0.005*20)) = 0.00806 A  (8mA/LSB)
 * 满量程 = +-1.65V/(0.005*20) = +-16.5A                                        */
#define ADC_AMP_PER_LSB    (ADC_VREF / (ADC_FULL_SCALE * (R_SHUNT_OHM * CSA_GAIN)))

/* 相电流符号：如果实测电流方向与指令相反，把这里改成 -1.0f                     */
#define CURRENT_SIGN       (1.0f)

/* ==========================================================================
 * 2. 电机参数（电流环 PI 的 Kp/Ki 由这里自动算出，请按实际电机修改）
 * ========================================================================== */
#define MOTOR_POLE_PAIRS   14
#define MOTOR_R_OHM        4.36f         /* 相电阻(Ohm) —— 模式7 实测: 4.36 ohm  */
#define MOTOR_L_H          0.00116f      /* 相电感(H) —— 模式7 实测: 1.16 mH     */
#define CURRENT_BW_HZ      200.0f        /* 电流环期望带宽 (Hz)                  */

/* ==========================================================================
 * 3. PWM / 控制时序
 * ========================================================================== */
#define PWM_FREQ_HZ        20000.0f      /* 中心对齐，20kHz                      */
#define CTRL_DT            (1.0f / PWM_FREQ_HZ)   /* 50us 控制周期             */
#define TIM1_CLK_HZ        170000000u
#define PWM_PERIOD         4249u         /* 170MHz/(2*(4249+1)) = 20kHz          */
#define PWM_ARR_VAL        (PWM_PERIOD + 1u)

/* 占空比上限：给低边导通窗口留出 ADC 采样时间，0.92 约等于 85% 调制比          */
#define DUTY_MAX           0.92f

/* ADC 注入触发点：在计数器峰值(三相下管同时导通)之前 153 个计数 = 0.9us        */
#define ADC_TRIG_LEAD_CNT  153u

#define I_MAX_A            3.0f          /* 软件过流阈值(A)                       */

/* ==========================================================================
 * FOC 运行状态
 * ========================================================================== */
typedef struct
{
  float Vbus;            /* 母线电压(V)                                         */
  float InvVbus;         /* 1/Vbus                                              */

  float Ia, Ib, Ic;      /* 三相电流(A)，已去偏置                               */
  float Ialpha, Ibeta;   /* Clarke 结果                                         */
  float Id, Iq;          /* Park 结果                                           */
  float Id_ref, Iq_ref;  /* 电流给定(A)                                         */
  float Vd, Vq;          /* 电流环输出(V)                                       */
  float Du, Dv, Dw;      /* 实际写入的三相占空比                                */
  float Theta;           /* 本次计算使用的电角度(rad)                           */

  uint8_t Mode;          /* 0 = 电流闭环；1 = 开环电压(V/f)                     */
  float OlTheta;         /* 开环电角度(rad)                                     */
  float OlFreqHz;        /* 开环电频率(Hz)                                      */
  float OlVoltPu;        /* 开环电压幅值(标幺，相对 Vbus 的相电压)              */

  uint32_t Count;        /* 进入 FOC_Update 的次数                              */
} FOC_TypeDef;

extern FOC_TypeDef FOC;

/* ---- 初始化与运行 ---- */
void FOC_Init(float vbus);
void FOC_SetIdq(float id, float iq);
void FOC_Update(float ia, float ib, float ic, float elec_angle);
void FOC_SetOpenLoop(float freq_hz, float volt_pu);
void FOC_SetClosedLoop(void);
void FOC_Stop(void);

/* ---- 上电对齐 ---- */
void Motor_Align(float volt_pu, uint16_t hold_ms);

/* ---- SVPWM 与 PWM ---- */
void SVPWM_Set_Duty(float d, float q, float theta, float *du, float *dv, float *dw);
void SVPWM_AlphaBeta(float alpha, float beta, float *du, float *dv, float *dw);
void PWM_Set_Compare(float du, float dv, float dw);
void PWM_Disable(void);
void PWM_Enable(void);

#endif
