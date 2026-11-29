#ifndef __MT6701_H_
#define __MT6701_H_

#include "spi.h"
#include "gpio.h"
#include "arm_math.h"
#include "MotorRun.h"


#define Deg2Rad(deg) ((deg)*PI/180)
#define Rad2Deg(rad) ((rad)*180/PI)
#define CS_Enable HAL_GPIO_WritePin(MT6701_CSN_GPIO_Port,MT6701_CSN_Pin,GPIO_PIN_RESET)
#define CS_Disable HAL_GPIO_WritePin(MT6701_CSN_GPIO_Port,MT6701_CSN_Pin,GPIO_PIN_SET)

#define CS2_Enable HAL_GPIO_WritePin(GPIOA,GPIO_PIN_4,GPIO_PIN_RESET)
#define CS2_Disable HAL_GPIO_WritePin(GPIOA,GPIO_PIN_4,GPIO_PIN_SET)

#define POLE_PAIRS MOTOR_POLE_PAIRS

/* 角度全局量（MT6701.c 里定义） */
extern float          Angle;            /* 原始单圈机械角(rad, 0~2pi) */
extern float          Encoder_Angle;    /* 单圈机械角(rad, -pi~pi)    */
extern float          Motor_Angle;      /* 累计机械角(度)             */
extern volatile float Elec_Angle;       /* 电角度(rad)                */
extern volatile float Encoder_Offset;   /* 电角度零点                 */

float Diff_Indentify(float Diff,float Cycle);
void    Encoder_Init(void);
uint8_t Encoder_Read(void);
void  Encoder_SetZero(void);


#endif
