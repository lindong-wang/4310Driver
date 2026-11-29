#include "PID.h"

/* ------------------------------------------------------------------------- */
/*  初始化                                                                    */
/* ------------------------------------------------------------------------- */
void PID_Init(PID_Handle *h, float kp, float ki, float kd, float dt,
              float outmax, float outmin)
{
  h->Kp = kp;
  h->Ki = ki;
  h->Kd = kd;

  h->dt = (dt > 0.0f) ? dt : 0.001f;

  h->outmax = outmax;
  h->outmin = outmin;

  /* 积分项上限直接取输出限幅：积分本身就在输出量纲里，不需要再猜一个数       */
  h->intmax = outmax;
  h->intmin = outmin;

  PID_Reset(h);
}

void PID_Reset(PID_Handle *h)
{
  h->err      = 0.0f;
  h->err_last = 0.0f;
  h->integ    = 0.0f;
  h->out      = 0.0f;
}

/* ------------------------------------------------------------------------- */
/*  位置式 PI(D)，条件积分抗饱和                                               */
/* ------------------------------------------------------------------------- */
float PID_Calculate(PID_Handle *h, float err)
{
  float p, d, out;

  h->err = err;

  /* 先按"不积分"算一次输出，若已经饱和且误差还在往饱和方向推，就停止积分     */
  p   = h->Kp * err;
  out = p + h->integ;

  if (!(((out >= h->outmax) && (err > 0.0f)) ||
        ((out <= h->outmin) && (err < 0.0f))))
  {
    h->integ += h->Ki * err * h->dt;

    if (h->integ > h->intmax) h->integ = h->intmax;
    if (h->integ < h->intmin) h->integ = h->intmin;
  }

  /* 微分项（Kd = 0 时完全跳过，省时间）                                       */
  if (h->Kd != 0.0f)
  {
    d = h->Kd * (err - h->err_last) / h->dt;
  }
  else
  {
    d = 0.0f;
  }
  h->err_last = err;

  out = p + h->integ + d;

  if (out > h->outmax) out = h->outmax;
  if (out < h->outmin) out = h->outmin;

  h->out = out;
  return out;
}

/* ------------------------------------------------------------------------- */
/*  外环                                                                      */
/* ------------------------------------------------------------------------- */
float Speed_Loop(PID_Handle *h, float target_speed, float speed)
{
  return PID_Calculate(h, target_speed - speed);
}

float Position_Loop(PID_Handle *h, float target_position, float position)
{
  return PID_Calculate(h, target_position - position);
}

float Torque_q_Loop(PID_Handle *h, float target_iq, float iq)
{
  return PID_Calculate(h, target_iq - iq);
}

float Torque_d_Loop(PID_Handle *h, float target_id, float id)
{
  return PID_Calculate(h, target_id - id);
}

/* ------------------------------------------------------------------------- */
/*  MIT 阻抗控制（Kp/Kd 直接作用于输出，没有积分项）                          */
/* ------------------------------------------------------------------------- */
void MIT_Init(MIT_Handle *m, float kp, float kd, float ff, float outmax, float outmin)
{
  m->Kp     = kp;
  m->Kd     = kd;
  m->Ff     = ff;
  m->OutMax = outmax;
  m->OutMin = outmin;
  m->Output = 0.0f;
}

float MIT_Calculate(MIT_Handle *m, float position_error, float speed_error)
{
  m->Output = m->Kp * position_error + m->Kd * speed_error + m->Ff;

  if (m->Output > m->OutMax) m->Output = m->OutMax;
  if (m->Output < m->OutMin) m->Output = m->OutMin;

  return m->Output;
}
