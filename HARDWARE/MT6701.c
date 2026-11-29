#include "MT6701.h"
#include "spi.h"

#define TWO_PI_F      6.28318531f
#define ENC_FULL      16384.0f          /* MT6701 是 14bit 绝对角度 */

uint8_t MT6701_Data[2]={0};
float Motor_Angle;
volatile int Angle_Raw=0;
float Encoder_Angle=0;
volatile float Elec_Angle;
float Angle;
float motor_logic_angle;
uint8_t Align_Mode=0;

/* 电角度零点：上电对齐时由 Encoder_SetZero() 写入 */
volatile float Encoder_Offset = 0.0f;

float Diff_Indentify(float Diff,float Cycle)
{
	if(Diff<-Cycle/2)
	{
	  Diff+=Cycle;
	}
	else if(Diff>Cycle/2)
	{
	  Diff-=Cycle;
	}
	return Diff;
}

/* 编码器初始化：清掉可能残留的传输状态。
 * 说明：原来用 SPI3+DMA 连续读，实测 DMA 会卡死（CS 一直拉低、RX FIFO 满、
 *       RXDMAEN 没置位），所以改成在控制中断里阻塞读 2 字节，带超时。       */
void Encoder_Init(void)
{
	HAL_SPI_Abort(&hspi3);
	CS_Disable;
}

/* 阻塞读取 MT6701（SSI 14bit），返回 1=成功。耗时约 6us @2.65MHz */
uint8_t Encoder_Read(void)
{
	uint8_t tx[2] = {0xFF, 0xFF};
	uint8_t rx[2] = {0, 0};

	CS_Enable;
	if (HAL_SPI_TransmitReceive(&hspi3, tx, rx, 2, 1) != HAL_OK)
	{
		CS_Disable;
		return 0;
	}
	CS_Disable;

	MT6701_Data[0] = rx[0];
	MT6701_Data[1] = rx[1];

	Angle_Raw = ((uint16_t)rx[0] << 6) | ((uint16_t)rx[1] >> 2);
	Angle = TWO_PI_F * (float)Angle_Raw / ENC_FULL;

	Encoder_Angle = Diff_Indentify(Angle, TWO_PI_F);

	{
		static float encoder_angle_last = 0;
		static int once = 1;
		float diff_angle;

		if (once) { once = 0; encoder_angle_last = Encoder_Angle; }

		diff_angle = Diff_Indentify(Encoder_Angle - encoder_angle_last, TWO_PI_F);
		encoder_angle_last = Encoder_Angle;
		motor_logic_angle = Diff_Indentify(motor_logic_angle + diff_angle, TWO_PI_F);
	}

	Motor_Angle = Rad2Deg(motor_logic_angle);
	Elec_Angle = Diff_Indentify(Angle - Encoder_Offset, TWO_PI_F) * (float)POLE_PAIRS;

	return 1;
}

/* 把当前机械角记为电角度 0 点（d 轴对齐结束后调用） */
void Encoder_SetZero(void)
{
	Encoder_Offset = Angle;
}


