#ifndef __DRV8323_H
#define __DRV8323_H

#include "stm32g4xx_hal.h"  

#include <stdio.h>
#include <string.h>

#define SPI_SCLK_PORT    GPIOA
#define SPI_SCLK_PIN     GPIO_PIN_5

#define SPI_MOSI_PORT    GPIOA
#define SPI_MOSI_PIN     GPIO_PIN_7

#define SPI_MISO_PORT    GPIOA
#define SPI_MISO_PIN     GPIO_PIN_6

#define CSN_PWM_PIN    GPIO_PIN_4
#define CSN_PWM_PORT   GPIOA
#define GATE_EN_PIN    GPIO_PIN_10
#define GATE_EN_PORT   GPIOB
#define DC_CAL_PORT    GPIOA
#define DC_CAL_PIN     GPIO_PIN_3

// -------------------------- DRV8323 寄存器地址定义 --------------------------
#define REG_STATUS1    0x00  // 故障状态寄存器1（只读）
#define REG_STATUS2    0x01  // 故障状态寄存器2（只读）
#define REG_CTRL1      0x02  // 驱动器控制寄存器
#define REG_GATE_HS    0x03  // 高侧栅极驱动控制寄存器
#define REG_GATE_LS    0x04  // 低侧栅极驱动控制寄存器
#define REG_OCP        0x05  // 过流保护(OCP)控制寄存器
#define REG_CSA        0x06  // 电流采样放大器(CSA)控制寄存器（仅DRV8323/8323R）

// -------------------------- REG_CTRL1 (0x02) 位定义 --------------------------
#define DIS_CPUV       (1 << 9)  // 0=使能欠压保护 1=禁用
#define DIS_GDF        (1 << 8)  // 0=使能栅极驱动故障 1=禁用
#define OTW_REP        (1 << 7)  // 0=仅nFAULT报告过温 1=nFAULT和nOCTW都报告
#define PWM_6CH        (0 << 5)  // 6路独立PWM模式（FOC推荐）
#define PWM_3CH        (1 << 5)  // 3路互补PWM模式
#define PWM_1CH        (2 << 5)  // 1路PWM模式
#define PWM_INDEPENDENT (3 << 5) // 独立PWM模式
#define PWM_SYNC_RECT  (0 << 4)  // 1PWM模式下同步整流
#define PWM_DIODE_FLYWHEEL (1 << 4) // 1PWM模式下二极管续流
#define COAST          (1 << 2)  // 写1所有MOSFET高阻（滑行）
#define BRAKE          (1 << 1)  // 写1所有低侧MOSFET导通（刹车）
#define CLR_FLT        (1 << 0)  // 写1清除所有故障锁存（自动回0）

// -------------------------- REG_GATE_HS (0x03) 位定义 --------------------------
#define SPI_UNLOCK     (3 << 8)  // 正确解锁值
#define SPI_LOCK       (6 << 8)  // 正确锁定值
// 高侧栅极驱动源电流（IDRIVEP_HS）
#define IDRIVEP_10MA   (0 << 4)
#define IDRIVEP_30MA   (1 << 4)
#define IDRIVEP_60MA   (2 << 4)
#define IDRIVEP_80MA   (3 << 4)
#define IDRIVEP_120MA  (4 << 4)
#define IDRIVEP_140MA  (5 << 4)
#define IDRIVEP_170MA  (6 << 4)
#define IDRIVEP_190MA  (7 << 4)
#define IDRIVEP_260MA  (8 << 4)
#define IDRIVEP_330MA  (9 << 4)
#define IDRIVEP_370MA  (10 << 4)
#define IDRIVEP_440MA  (11 << 4)
#define IDRIVEP_570MA  (12 << 4)
#define IDRIVEP_680MA  (13 << 4)
#define IDRIVEP_820MA  (14 << 4)  // 正确820mA
#define IDRIVEP_1000MA (15 << 4)  // 新增1000mA
// 高侧栅极驱动灌电流（IDRIVEN_HS）
#define IDRIVEN_20MA   (0 << 0)
#define IDRIVEN_60MA   (1 << 0)
#define IDRIVEN_120MA  (2 << 0)
#define IDRIVEN_160MA  (3 << 0)
#define IDRIVEN_240MA  (4 << 0)
#define IDRIVEN_280MA  (5 << 0)
#define IDRIVEN_340MA  (6 << 0)
#define IDRIVEN_380MA  (7 << 0)
#define IDRIVEN_520MA  (8 << 0)
#define IDRIVEN_660MA  (9 << 0)
#define IDRIVEN_740MA  (10 << 0)
#define IDRIVEN_880MA  (11 << 0)
#define IDRIVEN_1140MA (12 << 0)
#define IDRIVEN_1360MA (13 << 0)
#define IDRIVEN_1640MA (14 << 0)
#define IDRIVEN_2000MA (15 << 0)

// -------------------------- REG_GATE_LS (0x04) 位定义 --------------------------
#define CBC_MODE       (1 << 10) // 0=逐周期限流 1=连续限流
#define TDRIVE_500NS   (0 << 8)  // 栅极驱动时间
#define TDRIVE_1000NS  (1 << 8)
#define TDRIVE_2000NS  (2 << 8)
#define TDRIVE_4000NS  (3 << 8)
// 低侧栅极驱动源电流（同高侧）
#define IDRIVEP_LS_10MA   IDRIVEP_10MA
#define IDRIVEP_LS_190MA  IDRIVEP_190MA
#define IDRIVEP_LS_820MA  IDRIVEP_820MA
// 低侧栅极驱动灌电流（同高侧）
#define IDRIVEN_LS_20MA   IDRIVEN_20MA
#define IDRIVEN_LS_1140MA IDRIVEN_1140MA
#define IDRIVEN_LS_2000MA IDRIVEN_2000MA

// -------------------------- REG_OCP (0x05) 位定义 --------------------------
#define TRETRY_4MS     (0 << 10) // OCP重试时间
#define TRETRY_50US    (1 << 10)
#define DEAD_TIME_50NS (0 << 8)  // 死区时间
#define DEAD_TIME_100NS (1 << 8)
#define DEAD_TIME_200NS (2 << 8)
#define DEAD_TIME_400NS (3 << 8)
#define OCP_SHUTDOWN   (0 << 6)  // OCP模式：限流关断
#define OCP_RETRY      (1 << 6)  // OCP模式：自动重试
#define OCP_REPORT     (2 << 6)  // OCP模式：仅上报故障
#define OCP_DISABLE    (3 << 6)  // OCP模式：禁用过流保护
#define OCP_DEG_2US    (0 << 4)  // 过流消隐时间
#define OCP_DEG_4US    (1 << 4)
#define OCP_DEG_6US    (2 << 4)
#define OCP_DEG_8US    (3 << 4)
// VDS过流阈值（VDS_LVL）
#define VDS_0P06V      (0 << 0)
#define VDS_0P13V      (1 << 0)
#define VDS_0P20V      (2 << 0)
#define VDS_0P26V      (3 << 0)
#define VDS_0P31V      (4 << 0)
#define VDS_0P45V      (5 << 0)
#define VDS_0P53V      (6 << 0)
#define VDS_0P60V      (7 << 0)
#define VDS_0P68V      (8 << 0)
#define VDS_0P75V      (9 << 0)
#define VDS_0P94V      (10 << 0)
#define VDS_1P13V      (11 << 0)
#define VDS_1P30V      (12 << 0)
#define VDS_1P50V      (13 << 0)
#define VDS_1P70V      (14 << 0)
#define VDS_1P88V      (15 << 0)

// -------------------------- REG_CSA (0x06) 位定义（仅DRV8323） --------------------------
#define CSA_SHUNT      (0 << 10) // 电流采样方式：外部分流电阻
#define CSA_FET        (1 << 10) // 电流采样方式：MOSFET VDS采样
#define VREF_1P65V     (1 << 9)  // 双向模式，3.3V参考时中心在1.65V
#define VREF_3P3V      (0 << 9)  // 仅用于单向采样
#define LS_REF_2V      (0 << 8)  // 低侧VDS参考范围
#define LS_REF_1V      (1 << 8)
#define CSA_GAIN_5X    (0 << 6)  // CSA增益
#define CSA_GAIN_10X   (1 << 6)
#define CSA_GAIN_20X   (2 << 6)
#define CSA_GAIN_40X   (3 << 6)
#define DIS_SEN        (1 << 5)  //  1=禁用感测过流故障
#define SEN            (0 << 5)  //  0=启用
#define ASENSE         (0 << 4)  // 正常电流检测放大器 A 操作
#define CSA_CAL_A      (1 << 4)  // 写1校准A相CSA
#define BSENSE         (0 << 3)  // 正常电流检测放大器 B 操作
#define CSA_CAL_B      (1 << 3)  // 写1校准B相CSA
#define CSENSE         (0 << 2)  // 正常电流检测放大器 C 操作
#define CSA_CAL_C      (1 << 2)  // 写1校准C相CSA
#define SEN_LVL_0P25V  (0 << 0)  // 分流电阻过流阈值
#define SEN_LVL_0P5V   (1 << 0)
#define SEN_LVL_0P75V  (2 << 0)
#define SEN_LVL_1V     (3 << 0)

// -------------------------- 全局变量声明 --------------------------
extern SPI_HandleTypeDef hspi1;  // 由CubeMX生成的SPI句柄
extern volatile uint16_t iA_offset;
extern volatile uint16_t iB_offset;
extern volatile uint16_t iC_offset;

// -------------------------- 函数声明 --------------------------
uint16_t DRV8323_Read(uint8_t addr);
void DRV8323_Write(uint8_t addr, uint16_t data);
void DRV8323_Init(void);
void DRV8323_ClearFault(void);
void DRV8323_Calibrate_DC_CAL(void);
void DRV8323_Calibrate_Internal(void);
uint8_t DRV8323_WriteVerify(uint8_t addr, uint16_t data);
void DRV8323_VerifyAllRegs(void);

#endif
