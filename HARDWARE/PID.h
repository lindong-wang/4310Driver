#ifndef __PID_H_
#define __PID_H_

#include <stdint.h>

/* 位置式 PI(D)，积分项与输出同为"被控量纲"，带条件积分抗饱和。
 * Kp 单位 = 输出/误差；Ki 单位 = 输出/(误差*秒)；Kd 单位 = 输出/(误差/秒)。
 * dt = 调用周期(秒)，必须与调用频率一致。
 */
typedef struct
{
  float Kp;
  float Ki;
  float Kd;
  float dt;

  float err;          /* 本次误差 */
  float err_last;     /* 上次误差（微分用） */
  float integ;        /* 积分项，已乘 Ki，单位为输出量纲 */

  float out;          /* 上次输出 */
  float outmax;
  float outmin;
  float intmax;       /* 积分项限幅（输出量纲） */
  float intmin;
} PID_Handle;

typedef struct
{
  float Kp;
  float Kd;
  float Ff;
  float OutMax;
  float OutMin;
  float Output;
} MIT_Handle;

void  PID_Init(PID_Handle *h, float kp, float ki, float kd, float dt,
               float outmax, float outmin);
void  PID_Reset(PID_Handle *h);
float PID_Calculate(PID_Handle *h, float err);

/* 外环辅助函数：err = target - feedback */
float Speed_Loop(PID_Handle *h, float target_speed, float speed);
float Position_Loop(PID_Handle *h, float target_position, float position);
float Torque_q_Loop(PID_Handle *h, float target_iq, float iq);
float Torque_d_Loop(PID_Handle *h, float target_id, float id);

void  MIT_Init(MIT_Handle *m, float kp, float kd, float ff, float outmax, float outmin);
float MIT_Calculate(MIT_Handle *m, float position_error, float speed_error);

#endif
