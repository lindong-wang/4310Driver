#include "drv8323.h"
#include "adc.h"
#include "stdio.h"
#include "led.h"
static void SPI_Delay(void)
{
    for(volatile uint32_t i = 200; i > 0; i--);
}
// -------------------------- 模拟SPI 16bit收发 (CPOL=0, CPHA=0, MSB) --------------------------
static uint16_t DRV_SPI_Transfer(uint16_t tx_data)
{

    uint16_t rx_data = 0U;
    uint8_t  bit_cnt;

    HAL_GPIO_WritePin(CSN_PWM_PORT, CSN_PWM_PIN, GPIO_PIN_RESET);
    SPI_Delay();

    HAL_GPIO_WritePin(SPI_SCLK_PORT, SPI_SCLK_PIN, GPIO_PIN_RESET);
    SPI_Delay();

    for(bit_cnt = 0U; bit_cnt < 16U; bit_cnt++)
    {
        if(tx_data & (1U << 15))
        {
            HAL_GPIO_WritePin(SPI_MOSI_PORT, SPI_MOSI_PIN, GPIO_PIN_SET);
        }
        else
        {
            HAL_GPIO_WritePin(SPI_MOSI_PORT, SPI_MOSI_PIN, GPIO_PIN_RESET);
        }
        SPI_Delay();

        HAL_GPIO_WritePin(SPI_SCLK_PORT, SPI_SCLK_PIN, GPIO_PIN_SET);
        SPI_Delay();

        rx_data <<= 1U;
        if(HAL_GPIO_ReadPin(SPI_MISO_PORT, SPI_MISO_PIN))
        {
            rx_data |= 0x01U;
        }

        HAL_GPIO_WritePin(SPI_SCLK_PORT, SPI_SCLK_PIN, GPIO_PIN_RESET);
        SPI_Delay();

        tx_data <<= 1U;
    }

    SPI_Delay();
    HAL_GPIO_WritePin(CSN_PWM_PORT, CSN_PWM_PIN, GPIO_PIN_SET);
    SPI_Delay();

    return rx_data;
}

// -------------------------- 寄存器读函数 --------------------------
uint16_t DRV8323_Read(uint8_t addr)
{
    // 读指令: Bit15=1 , 地址 Bit14~Bit11
    uint16_t tx_cmd = (1U << 15) | ((addr & 0x0FU) << 11);
    uint16_t rx_data = DRV_SPI_Transfer(tx_cmd);

    // 只保留低11位有效数据
    return rx_data & 0x07FFU;
}

// -------------------------- 寄存器写函数 --------------------------
void DRV8323_Write(uint8_t addr, uint16_t data)
{
    // 写指令: Bit15=0 , 地址Bit14~Bit11 + 低11位数据
    uint16_t tx_cmd = ((addr & 0x0FU) << 11) | (data & 0x07FFU);
    DRV_SPI_Transfer(tx_cmd);
    HAL_Delay(1);
}

// -------------------------- 清除所有故障 --------------------------
void DRV8323_ClearFault(void)
{
    DRV8323_Write(REG_CTRL1, CLR_FLT);
    HAL_Delay(1);
    DRV8323_Read(REG_STATUS1);
    DRV8323_Read(REG_STATUS2);
}

// -------------------------- 寄存器读写校验 --------------------------
uint8_t DRV8323_WriteVerify(uint8_t addr, uint16_t data)
{
    DRV8323_Write(addr, data);
    HAL_Delay(1);
    uint16_t readback = DRV8323_Read(addr);
    return (readback == (data & 0x07FFU)) ? 0U : 1U;
}

// -------------------------- 寄存器批量打印校验 --------------------------
void DRV8323_VerifyAllRegs(void)
{
    printf("REG_STATUS1: 0x%03X\r\n", DRV8323_Read(REG_STATUS1));
    printf("REG_STATUS2: 0x%03X\r\n", DRV8323_Read(REG_STATUS2));
    printf("REG_CTRL1:   0x%03X\r\n", DRV8323_Read(REG_CTRL1));
    printf("REG_GATE_HS: 0x%03X\r\n", DRV8323_Read(REG_GATE_HS));
    printf("REG_GATE_LS: 0x%03X\r\n", DRV8323_Read(REG_GATE_LS));
    printf("REG_OCP:     0x%03X\r\n", DRV8323_Read(REG_OCP));
    printf("REG_CSA:     0x%03X\r\n\r\n", DRV8323_Read(REG_CSA));
}

// -------------------------- DRV8323 初始化 --------------------------
void DRV8323_Init(void)
{
    // 复位芯片
    HAL_GPIO_WritePin(GATE_EN_PORT, GATE_EN_PIN, GPIO_PIN_RESET);
    HAL_Delay(10);
    HAL_GPIO_WritePin(GATE_EN_PORT, GATE_EN_PIN, GPIO_PIN_SET);
    HAL_Delay(50); // 增加到50ms，确保芯片完全唤醒

    // 2. 高侧栅极驱动
		DRV8323_Write(REG_GATE_HS, SPI_UNLOCK);
		HAL_Delay(1);

		// 驱动电流配置
		uint16_t gate_hs_config = SPI_UNLOCK | IDRIVEP_820MA | IDRIVEN_1140MA;
		DRV8323_Write(REG_GATE_HS, gate_hs_config);
		HAL_Delay(1);

    // 3. 低侧栅极驱动
    uint16_t gate_ls_config = TDRIVE_1000NS | IDRIVEP_LS_820MA | IDRIVEN_LS_1140MA;
    DRV8323_Write(REG_GATE_LS, gate_ls_config);

    // 4. 过流保护配置
    uint16_t ocp_config = TRETRY_50US | DEAD_TIME_100NS | OCP_RETRY | OCP_DEG_4US | VDS_0P53V;
    DRV8323_Write(REG_OCP, ocp_config);

    // 5. CSA电流采样
    uint16_t csa_config = CSA_SHUNT | VREF_1P65V | CSA_GAIN_20X | SEN_LVL_0P5V;
    DRV8323_Write(REG_CSA, csa_config);

    // REG_CTRL1
    uint16_t ctrl1_config = PWM_6CH | OTW_REP;
    DRV8323_Write(REG_CTRL1, ctrl1_config);

    // 批量读回校验
    DRV8323_VerifyAllRegs();

    // 清除故障
    DRV8323_ClearFault();
}
// -------------------------- 外部DC_CAL引脚校准 --------------------------
// -------------------------- 外部DC_CAL引脚校准 --------------------------
void DRV8323_Calibrate_DC_CAL(void)
{
  /* 注意：不要用 DRV8323 的 CAL 引脚标定。
   * CAL 会把 SOx 强制到 VREF/2，实测这个点与"真实零电流工作点"差几十 mV
   * （约 0.4A 的假直流偏置），所以直接在三相占空比 50%(相电压为 0) 的
   * 正常模式下采真实工作点。调用时 PWM 已经启动、电机静止、电流为 0。   */
  HAL_GPIO_WritePin(DC_CAL_PORT, DC_CAL_PIN, GPIO_PIN_RESET);
  HAL_Delay(2);

  ADC_CurrentOffsetCalib(256);
}

// -------------------------- DRV8323 内部CSA校准 --------------------------
void DRV8323_Calibrate_Internal(void)
{
    DRV8323_Write(REG_CSA, CSA_SHUNT | VREF_1P65V | CSA_GAIN_20X | SEN_LVL_0P5V |
                         CSA_CAL_A | CSA_CAL_B | CSA_CAL_C);
    HAL_Delay(1);
    DRV8323_Write(REG_CSA, CSA_SHUNT | VREF_1P65V | CSA_GAIN_20X | SEN_LVL_0P5V |
	                       ASENSE  | BSENSE | CSENSE);
    DRV8323_ClearFault();
}