#include "MotorRun.h"
#include "PID.h"
#include "MT6701.h"
#include "main.h"
#include <arm_math.h>
#include <math.h>

/* ==========================================================================
 *  说明
 *  ------------------------------------------------------------------------
 *  1) 所有电压量都用"伏特"表示，占空比前再除以母线电压，这样做电流环增益
 *     与母线电压无关，换电源也不用重新调参。
 *  2) SVPWM 使用标准的三相零序注入(min/max)，输出占空比 = 0.5 + 相电压标幺值，
 *     电压矢量幅值不再有 0.866/0.577 之类的隐性缩放。
 *  3) 占空比上限 DUTY_MAX 不是随便设的：低边采样必须在三相下管同时导通的窗口
 *     内完成，占空比越高窗口越窄，所以这里留了 8% 的余量。
 * ========================================================================== */

#define SQRT3_OVER_2       0.86602540f
#define ONE_OVER_SQRT3     0.57735027f
#define TWO_PI_F           6.28318531f

FOC_TypeDef FOC;

/* 电流反馈一阶低通：alpha=0.25 @20kHz -> 截止约 900Hz，
 * 用来压掉开关噪声，避免它被电流环放大成电压纹波(可听抖动)。 */
#define CURRENT_LPF_ALPHA   0.25f
static float s_id_f = 0.0f, s_iq_f = 0.0f;

static PID_Handle s_pid_d;
static PID_Handle s_pid_q;
static float s_v_lim = 0.0f;        /* 相电压峰值上限(V) */

/* ------------------------------------------------------------------------- */
/*  三相零序注入 SVPWM                                                        */
/*  alpha/beta: 相电压标幺值(除以 Vbus)，幅值 <= 1/sqrt(3) 为线性区            */
/* ------------------------------------------------------------------------- */
void SVPWM_AlphaBeta(float alpha, float beta, float *du, float *dv, float *dw)
{
  float u, v, w, vmax, vmin, offset, span, k;

  /* 反 Clarke */
  u = alpha;
  v = -0.5f * alpha + SQRT3_OVER_2 * beta;
  w = -0.5f * alpha - SQRT3_OVER_2 * beta;

  vmax = u;
  if (v > vmax) vmax = v;
  if (w > vmax) vmax = w;
  vmin = u;
  if (v < vmin) vmin = v;
  if (w < vmin) vmin = w;

  /* 零序电压：把三相的中点拉到 (vmax+vmin)/2，等效于 SVPWM 的七段式        */
  offset = -0.5f * (vmax + vmin);
  u += offset;
  v += offset;
  w += offset;

  /* 过调制 + 低边采样窗口保护：整体等比缩小，保持电压矢量方向不变           */
  span = vmax - vmin;                       /* 此时 vmax' = +span/2, vmin' = -span/2 */
  if (span > 2.0f * (DUTY_MAX - 0.5f))       /* span > 0.84 时占空比会超过 0.92     */
  {
    k = (2.0f * (DUTY_MAX - 0.5f)) / span;
    u *= k;
    v *= k;
    w *= k;
  }

  *du = 0.5f + u;
  *dv = 0.5f + v;
  *dw = 0.5f + w;
}

/* ------------------------------------------------------------------------- */
/*  dq -> 占空比                                                              */
/*  d,q 为相电压标幺值： |V| <= 0.577 为线性区                                 */
/* ------------------------------------------------------------------------- */
void SVPWM_Set_Duty(float d, float q, float theta, float *du, float *dv, float *dw)
{
  float s = arm_sin_f32(theta);
  float c = arm_cos_f32(theta);

  /* 反 Park */
  float alpha = d * c - q * s;
  float beta  = d * s + q * c;

  SVPWM_AlphaBeta(alpha, beta, du, dv, dw);
}

/* ------------------------------------------------------------------------- */
/*  写比较寄存器                                                              */
/*  在中断里调用时 CCR 预装载会在下一个更新事件生效，不会产生半周期毛刺        */
/* ------------------------------------------------------------------------- */
void PWM_Set_Compare(float du, float dv, float dw)
{
  uint32_t primask = __get_PRIMASK();

  __disable_irq();

  if (du > DUTY_MAX) du = DUTY_MAX;
  if (du < 0.0f)     du = 0.0f;
  if (dv > DUTY_MAX) dv = DUTY_MAX;
  if (dv < 0.0f)     dv = 0.0f;
  if (dw > DUTY_MAX) dw = DUTY_MAX;
  if (dw < 0.0f)     dw = 0.0f;

  TIM1->CCR1 = (uint32_t)(du * (float)PWM_ARR_VAL + 0.5f);
  TIM1->CCR2 = (uint32_t)(dv * (float)PWM_ARR_VAL + 0.5f);
  TIM1->CCR3 = (uint32_t)(dw * (float)PWM_ARR_VAL + 0.5f);

  __set_PRIMASK(primask);
}

/* ------------------------------------------------------------------------- */
/*  关断六路输出（自由停车）                                                  */
/* ------------------------------------------------------------------------- */
void PWM_Disable(void)
{
  TIM1->BDTR &= ~TIM_BDTR_MOE;
}

/* 重新打开六路输出：模式 0 的 FOC_Stop 会关掉 MOE，切回闭环时必须打开 */
void PWM_Enable(void)
{
  TIM1->BDTR |= TIM_BDTR_MOE;
}

/* ------------------------------------------------------------------------- */
/*  FOC 初始化                                                                */
/* ------------------------------------------------------------------------- */
void FOC_Init(float vbus)
{
  float wc;

  if ((vbus < 5.0f) || (vbus > 60.0f))
  {
    vbus = VBUS_NOMINAL_V;          /* 母线采样异常时退回额定值 */
  }

  FOC.Vbus    = vbus;
  FOC.InvVbus = 1.0f / vbus;

  /* 线性调制区相电压峰值 = Vbus/sqrt(3) */
  s_v_lim = ONE_OVER_SQRT3 * vbus * DUTY_MAX;

  /* Kp = wc*L, Ki = wc*R  —— 按电流环带宽折算，换电机只改 MotorRun.h 即可    */
  wc = TWO_PI_F * CURRENT_BW_HZ;
  PID_Init(&s_pid_d, wc * MOTOR_L_H, wc * MOTOR_R_OHM, 0.0f, CTRL_DT,  s_v_lim, -s_v_lim);
  PID_Init(&s_pid_q, wc * MOTOR_L_H, wc * MOTOR_R_OHM, 0.0f, CTRL_DT,  s_v_lim, -s_v_lim);

  FOC.Mode     = 0;
  FOC.Id_ref   = 0.0f;
  FOC.Iq_ref   = 0.0f;
  FOC.OlTheta  = 0.0f;
  FOC.OlFreqHz = 5.0f;
  FOC.OlVoltPu = 0.05f;
  FOC.Count    = 0;
  s_id_f = 0.0f;
  s_iq_f = 0.0f;

  PWM_Set_Compare(0.5f, 0.5f, 0.5f);
}

void FOC_SetIdq(float id, float iq)
{
  if (iq >  I_MAX_A) iq =  I_MAX_A;
  if (iq < -I_MAX_A) iq = -I_MAX_A;

  FOC.Id_ref = id;
  FOC.Iq_ref = iq;
}

void FOC_SetOpenLoop(float freq_hz, float volt_pu)
{
  FOC.Mode     = 1;
  FOC.OlFreqHz = freq_hz;
  FOC.OlVoltPu = volt_pu;
  FOC.OlTheta  = 0.0f;
  PID_Reset(&s_pid_d);
  PID_Reset(&s_pid_q);
}

/* 从开环切回电流闭环：清掉开环期间攒下的积分（可能已经饱和） */
void FOC_SetClosedLoop(void)
{
  FOC.Mode = 0;
  PWM_Enable();
  PID_Reset(&s_pid_d);
  PID_Reset(&s_pid_q);
}

void FOC_Stop(void)
{
  FOC.Mode   = 0;
  FOC.Id_ref = 0.0f;
  FOC.Iq_ref = 0.0f;
  PID_Reset(&s_pid_d);
  PID_Reset(&s_pid_q);
  PWM_Disable();
}

/* ------------------------------------------------------------------------- */
/*  20kHz FOC 主计算（在 ADC 注入完成中断里调用）                              */
/* ------------------------------------------------------------------------- */
void FOC_Update(float ia, float ib, float ic, float elec_angle)
{
  float alpha, beta, s, c, id, iq;
  float du, dv, dw;

  ia *= CURRENT_SIGN;
  ib *= CURRENT_SIGN;
  ic *= CURRENT_SIGN;

  /* ---- Clarke（等幅值变换）---- */
  alpha = ia;
  beta  = (ia + 2.0f * ib) * ONE_OVER_SQRT3;

  /* ---- Park ---- */
  s = arm_sin_f32(elec_angle);          /* 注意：本函数入参是弧度               */
  c = arm_cos_f32(elec_angle);
  id =  alpha * c + beta * s;
  iq = -alpha * s + beta * c;

  FOC.Ia     = ia;
  FOC.Ib     = ib;
  FOC.Ic     = ic;
  FOC.Ialpha = alpha;
  FOC.Ibeta  = beta;
  /* 电流反馈低通（只作用于控制与显示，不改变真实采样时刻） */
  s_id_f += CURRENT_LPF_ALPHA * (id - s_id_f);
  s_iq_f += CURRENT_LPF_ALPHA * (iq - s_iq_f);
  id = s_id_f;
  iq = s_iq_f;

  FOC.Id     = id;
  FOC.Iq     = iq;
  FOC.Theta  = elec_angle;
  FOC.Count++;

  if (FOC.Mode == 1)
  {
    /* ---- 开环电压(V/f)，用于验证采样和 SVPWM，不依赖编码器 ---- */
    FOC.OlTheta += TWO_PI_F * FOC.OlFreqHz * CTRL_DT;
    if (FOC.OlTheta >= TWO_PI_F) FOC.OlTheta -= TWO_PI_F;

    SVPWM_Set_Duty(0.0f, FOC.OlVoltPu, FOC.OlTheta, &du, &dv, &dw);
  }
  else
  {
    /* ---- 电流环 PI ---- */
    float vd = PID_Calculate(&s_pid_d, FOC.Id_ref - id);
    float vq = PID_Calculate(&s_pid_q, FOC.Iq_ref - iq);

    /* 电压矢量圆形限幅：超过线性区就等比缩小，避免过调制造成的电流畸变      */
    {
      float vmag = sqrtf(vd * vd + vq * vq);
      if (vmag > s_v_lim)
      {
        float k = s_v_lim / vmag;
        vd *= k;
        vq *= k;
      }
    }

    FOC.Vd = vd;
    FOC.Vq = vq;

    /* ---- 反 Park + SVPWM ---- */
    {
      float valpha = vd * c - vq * s;
      float vbeta  = vd * s + vq * c;
      SVPWM_AlphaBeta(valpha * FOC.InvVbus, vbeta * FOC.InvVbus, &du, &dv, &dw);
    }
  }

  FOC.Du = du;
  FOC.Dv = dv;
  FOC.Dw = dw;
  PWM_Set_Compare(du, dv, dw);
}

/* ------------------------------------------------------------------------- */
/*  上电对齐：d 轴加电压把转子拉到电角度 0，再记录编码器零点                   */
/*  必须在 foc_enable = 0 时调用                                              */
/* ------------------------------------------------------------------------- */
void Motor_Align(float volt_pu, uint16_t hold_ms)
{
  float du, dv, dw;
  uint32_t t;
  float last_angle, th;
  uint16_t still_cnt = 0;

  /* 1) 先低速开环旋转 1.2 秒，破除 1:13 摆线减速器的静摩擦。
   *    直接加静态矢量时转子经常"卡住不动"，而下面的静止判据会误判成
   *    "已经对齐"，导致编码器零点随机错位(实测会导致电流环饱和、直流
   *    电流灌在绕组里发热)。先转起来就一定能被拉到目标位置。            */
  for (t = 0; t < 1200u; t += 10u)
  {
    th = 6.28318531f * 1.5f * ((float)t * 0.001f);
    SVPWM_Set_Duty(0.0f, volt_pu * 0.7f, th, &du, &dv, &dw);
    PWM_Set_Compare(du, dv, dw);
    HAL_Delay(10);
  }

  /* 2) 施加固定 d 轴电压，让转子停到 0 度 */
  for (t = 0; t < 300u; t += 10u)
  {
    SVPWM_Set_Duty(volt_pu, 0.0f, 0.0f, &du, &dv, &dw);
    PWM_Set_Compare(du, dv, dw);
    HAL_Delay(10);
  }

  /* 3) 等转子真的停住：连续 200ms 角度变化小于阈值 */
  last_angle = Angle;
  for (t = 0; t < hold_ms; t += 10u)
  {
    float d;

    SVPWM_Set_Duty(volt_pu, 0.0f, 0.0f, &du, &dv, &dw);
    PWM_Set_Compare(du, dv, dw);
    HAL_Delay(10);

    d = Angle - last_angle;
    if (d < 0.0f) d = -d;
    if (d > 3.14159265f) d = 6.28318531f - d;
    last_angle = Angle;

    if (d < 0.0005f)
    {
      if (++still_cnt >= 20u) break;
    }
    else
    {
      still_cnt = 0;
    }
  }

  /* 4) 记录电角度零点 */
  Encoder_SetZero();


  SVPWM_Set_Duty(0.0f, 0.0f, 0.0f, &du, &dv, &dw);
  PWM_Set_Compare(du, dv, dw);
  HAL_Delay(50);
}
