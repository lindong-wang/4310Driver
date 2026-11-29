/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    fdcan.h
  * @brief   This file contains all the function prototypes for
  *          the fdcan.c file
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
/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __FDCAN_H__
#define __FDCAN_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

extern FDCAN_HandleTypeDef hfdcan1;

/* USER CODE BEGIN Private defines */

//���1
#define CAN_CMD_ID      0x200
#define CAN_STATE_ID    0x210
////���2
//#define CAN_CMD_ID      0x201
//#define CAN_STATE_ID    0x211
////���3
//#define CAN_CMD_ID      0x202
//#define CAN_STATE_ID    0x212
////���4
//#define CAN_CMD_ID      0x203
//#define CAN_STATE_ID    0x213

// float���ֽڻ�ת������
typedef union {
    float   f_val;
    uint8_t bytes[4];
} FloatConvert_t;

// ȫ�ֿ��Ʊ������ⲿ������
extern uint8_t  ctrl_mode;
extern float    target_position;
extern float    target_speed;

// ��������
void FDCAN_Filter_Init(void);
uint8_t FDCAN_Send(uint32_t id, uint8_t *data, uint8_t len);
void FDCAN_Send_StateToPC(void);

/* USER CODE END Private defines */

void MX_FDCAN1_Init(void);

/* USER CODE BEGIN Prototypes */

/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __FDCAN_H__ */

