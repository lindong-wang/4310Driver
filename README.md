# 4310 关节电机 FOC 驱动器（硬件 + 固件全开源）

基于 **STM32G431CBT6 + DRV8323RGSR + MT6701** 的三相 BLDC/PMSM 关节驱动器，配套 **GB4310 云台电机 + 1:13 摆线减速器**。
20 kHz 电流环、1 kHz 外环，支持位置 / 速度 / MIT / 转矩 / 开环调试等模式，实时数据经串口（921600）输出 8 通道波形。

> ✅ **已调通**：本仓库的固件与硬件在这块板上完成了电流环 → 速度环 → 位置环的串级闭环验证，实测数据见下方「实测结果」。固件上电默认 **模式 0（停机，输出关断）**，不会自己转。

![4310 关节驱动板实物](images/board_photo.png)

---

## 实测结果

本板（V1.1，24 V 供电）调试记录：

| 项目 | 结果 |
|------|------|
| 三相电流 | 正弦、互差约 120°、零偏已消除 |
| 电流环 | `Id ≈ 0`（±0.08 A），`Iq` 跟随给定，抖动约 16.6 mA |
| 速度环 | 给定 15 rad/s，实测 14.6~15.4 rad/s，误差 < 3% |
| 位置环（串级） | 静止保持 ±0.06°，947 Hz 离散振荡分量降低约 8 倍 |
| 极对数 | 开环 5 Hz 反推机械转速得 13.6，与代码中 `MOTOR_POLE_PAIRS = 14` 一致 |


---

## 硬件

| 项目 | 规格 |
|------|------|
| 板名 / 版本 | 4310 电机驱动板，V1.0（2026-05）→ V1.1（2026-09） |
| MCU | STM32G431CBT6（Cortex-M4F，170 MHz，128 KB Flash / 32 KB RAM，LQFP48） |
| 栅极驱动 | DRV8323RGSR（3 个半桥 + 3 路电流运放 + 电荷泵 + 内置 buck 供 3.3 V），SPI 配置 |
| 功率级 | 6 × BSC028N06NS（60 V / 2.8 mΩ），10 Ω 栅极电阻 + 自举二极管 |
| 采样 | 三相低边 5 mΩ Kelvin 采样 → DRV8323 CSA（20 倍，VREF = 3.3 V ⇒ 100 mV/A，±16.5 A） |
| 电压采样 | 母线 34.8 kΩ / 4.99 kΩ 分压（≈7.97:1）→ PB2（ADC2_IN12） |
| 编码器 | MT6701CT-STD（14 bit 单圈绝对，SPI3 + PA15 片选），板上直插 |
| 温度 | 2 路 10 kΩ NTC（电机 / 板），分别接 PB0、PB1（ADC1） |
| 电机 | GB4310 云台电机，14 对极，配 1:13 摆线减速器 |
| 通信 | USART1（PB6/PB7，921600 8N1，接外部 USB-TTL）+ FDCAN1（SN65HVD230 + 120 Ω 终端） |
| 输入 | 24 V DC，XT30PW(2+2) 输入 / 级联 + XT30PW 电机输出，SMAJ40CA TVS，母线分压 34.8 k / 4.99 k |
| 调试 | GH1.25-4P 的 SWD（3V3 / SWDIO / SWCLK / GND），板载红绿 LED |

**Gitee 镜像**（国内访问更快）：https://gitee.com/lindong-wang/4310Driver

**立创开源广场（OSHWHub）**：https://oshwhub.com/leonard12/project_yzluzlbd —— 在线看原理图 / BOM / 3D 模型，支持一键克隆工程。

硬件工程文件：[`4310电机驱动板.epro2`](4310电机驱动板.epro2)（嘉立创 EDA 专业版工程，含原理图 + PCB，可直接打开或导出 Gerber / BOM）。
不想装 EDA 的话，直接看导出的 PDF：[`4310电机驱动板.pdf`](4310电机驱动板.pdf)（原理图 / PCB / BOM / 装配图，共 7 页）。

| 三维·正面（顶面，V1.1） | 三维·背面（底面） |
|---|---|
| ![正面](images/pcb_top_v2.png) | ![背面](images/pcb_3d_bottom.png) |

原理图全图：

![原理图](images/sch_4310_v1.1.webp)

> 顶部为 V1.1 实物照片；3D 图由嘉立创 EDA 三维预览导出。看细节请用专业版打开 `.epro2`。

### 引脚分配

| 功能 | 引脚 | 说明 |
|------|------|------|
| PWM A/B/C 高侧 | PA8 / PA9 / PA10 | TIM1_CH1/2/3 |
| PWM A/B/C 低侧 | PB13 / PB14 / PB15 | TIM1_CH1N/2N/3N（高有效，无外部反相） |
| 相电流 IA/IB/IC | PA0 / PA1 / PA2 | ADC1_IN1/2/3（注入组，TIM1_CH4 触发） |
| 母线电压 | PB2 | ADC2_IN12 |
| 温度 | PB0 / PB1 | ADC1_IN15 / ADC1_IN12 |
| 编码器 MT6701 | PB3 / PB4 / PB5 + PA15 | SPI3 SCK/MISO/MOSI + CSN |
| DRV8323 SPI | PA5 / PA6 / PA7 + PA4 | 软件 SPI：SCK / MISO / MOSI / CS |
| DRV_EN | PB10 | 栅极驱动使能 |
| DRV_CAL | PA3 | 零偏校准引脚（固件已改用正常模式标定，不依赖它） |
| LED | PB12 / PB11 | 红 / 绿 |
| 串口 | PB6 / PB7 | USART1 TX/RX |
| CAN | PA11 / PA12 | FDCAN1 |
| 时钟 | 8 MHz HSE | PLL → 170 MHz |

### 原理图要点

- PWM 经 `PWM_A_H → U3.37 INHA`、`PWM_A_L → U3.38 INLA` **直连无反相** ⇒ 定时器输出极性必须为 `HIGH/HIGH`，否则死区期间上下管直通。
- 低边采样只在三相下管同时导通时有效：中心对齐下窗口以计数器峰值为中心，宽度 `(1−D)·T`。故 `DUTY_MAX = 0.92`，ADC 触发点放在峰值前约 0.9 µs（`CCR4 = ARR − 153`）。
- CSA 输出经 `56 Ω + 2.2 nF` 进 ADC，注入组采样时间取 12.5 周期（42.5 MHz 下三相共 1.76 µs）。

---

## 机械结构（减速器 3D 模型）

[`4310减速器/`](4310减速器/) 里是配套的 **1:13 摆线减速器** 3D 模型（SOLIDWORKS 原文件 + STEP 通用格式 + 整机装配 `4310驱动板.step`），可直接 3D 打印后与电机、驱动板装成完整关节模组。

| 项目 | 参数 |
|------|------|
| 减速比 | 1:13 |
| 传动形式 | 摆线针轮 |
| 轴承 | 7-13-4 ×1、10-15-4 ×2、40-50-6 薄壁 ×2 |
| 紧固件 | M3×30 内六角 ×若干 + M3 螺母 |

> ⚠️ **来源声明**：该减速器模型**非本人原创**，是在 B 站 UP 主 **C纸鸢C** 开源的摆线减速器工程基础上修改（适配 4310 关节外形与安装孔位）。
> 原始来源：[《【适配QD4310的摆线减速器】》](https://www.bilibili.com/video/BV1QVtc68E6b)
> 原工程著作权归原作者所有，模型的使用与再分发请遵守原作者授权。详见 [`4310减速器/README.md`](4310减速器/README.md)。

---

## 固件

### 目录结构

```
Core/           CubeMX 生成 + 应用层（main.c / adc.c / tim.c / usart.c / spi.c / fdcan.c）
HARDWARE/       驱动与算法
  MotorRun.c      SVPWM、Clarke/Park、电流环、编码器对齐
  PID.c           位置式 PI + 条件积分抗饱和
  DRV8323.c       栅极驱动配置、零偏标定
  MT6701.c        编码器读取（中断内阻塞读 + 1 ms 超时）
  LED.c / LowPassFilter.c
Drivers/        STM32G4 HAL + CMSIS
Middlewares/    CMSIS-DSP（Keil 用 arm_cortexM4lf_math.lib）
MDK-ARM/        Keil 工程 4310Driver.uvprojx + build.bat / flash.bat
4310Driver.ioc  CubeMX 工程
```

### 关键实现

- **电流采样**：TIM1_CH4（不接引脚）作 TRGO，注入组三通道在同一时刻采三相电流；触发边沿为 FALLING（上升计数经过 CCR4 时是下降沿）。
- **SVPWM**：三相零序注入（min/max 法），过调制时等比缩小，输出占空比 = 0.5 + 相电压标幺。
- **电流环**：20 kHz，按一阶 RL 被控对象自整定 `Kp = ωc·L`、`Ki = ωc·R`，输出用电压量纲再除以母线电压；电压圆限幅 + 条件积分抗饱和。
- **编码器对齐**：先低速开环转 1.2 s 破静摩擦，再施加 d 轴矢量，等转子真的停稳后才记录零点（大速比减速器静摩擦大，静态对齐容易误判）。
- **串级结构**：位置 → 速度 → 电流，速度环提供阻尼（直接位置环会在 1 kHz 采样下出现约 947 Hz 极限环）。

### 关键参数

集中在 `HARDWARE/MotorRun.h`，换电机只改这里（`Kp/Ki` 自动计算）：

```c
#define R_SHUNT_OHM       0.005f   // 采样电阻 5 mΩ
#define CSA_GAIN          20.0f    // DRV8323 电流运放增益
#define PWM_FREQ_HZ       20000.0f // 20 kHz 中心对齐
#define DUTY_MAX          0.92f    // 给低边采样留窗口
#define ADC_TRIG_LEAD_CNT 153u     // 峰值前约 0.9 µs
#define MOTOR_POLE_PAIRS  14
#define MOTOR_R_OHM       4.4f     // 相电阻，建议万用表实测
#define MOTOR_L_H         0.010f   // 相电感，建议实测
#define CURRENT_BW_HZ     200.0f   // 电流环带宽
#define I_MAX_A           3.0f     // 软件过流阈值
```

### 编译与烧录

需要 **Keil MDK 5** + STM32G4 器件支持包。

- 图形界面：打开 `MDK-ARM/4310Driver.uvprojx` → `F7` 编译 → `F8` 下载
- 命令行：`MDK-ARM/build.bat` 编译，`MDK-ARM/flash.bat` 通过 ST-Link 烧录

产物：`MDK-ARM/4310Driver/4310Driver.hex`

两个注意点：

- 源码中文注释为 **GBK** 编码（Keil 默认）。在 VS Code / GitHub 网页上看 `.c/.h` 会显示乱码，把编辑器编码切到 GBK/GB2312 即可。
- `tim.c` / `adc.c` 里有手工改过的配置（TRGO 选 OC4REF、CH4 触发通道、注入组采样时间 12.5 周期、中断优先级、PWM 极性）。**要用 CubeMX 重新生成代码时，必须先在 `.ioc` 里同步这几项**，否则会被覆盖回默认值。

### 控制模式

上电模式由 `Core/Src/main.c` 的 `DEMO_CTRL_MODE` 决定，运行中也可经 CAN 改写 `ctrl_mode`：

| 模式 | 功能 | 说明 |
|------|------|------|
| 0 | 停机 | **默认**，输出关断，不做对齐 |
| 1 | 位置 | 位置 → 速度 → 电流串级 |
| 2 | 速度 | 速度 → 电流串级 |
| 3 | MIT | 位置 / 速度 / 前馈力矩混合的阻抗控制 |
| 4 | 转矩 | `Target_q` 直接作为 iq 给定（A） |
| 5 | 开环 | V/f 开环，用于验证采样链路与相序 |
| 6 | 正弦跟随 | 位置正弦往复，便于观察闭环波形 |

模式 1/2/3/6 上电会自动对齐（约 1.5 s），转子先慢转一圈再「吸」住，属正常现象。

### 串口数据格式

`Display_Task()` 以 1 kHz 输出 8 通道 CSV，整数格式（省带宽）：

```
ia, ib, ic, id, iq, du, dv, dw
```

- 电流通道 ×1000，单位 **mA**
- 占空比通道 ×1000，单位 **‰**（0~1000）

中断内只写环形缓冲，主循环成块 `sprintf` + 阻塞发送，避免采样时刻抖动。串口助手或 VOFA+ 直接按 CSV 解析即可。

---

## 已知问题（欢迎 PR）

1. **C 相电流与 A/B 不完全一致**：带载时 `iA+iB+iC ≈ 0.3~0.5 A`，零电流时三路正常，疑似 C 相焊接/器件问题。控制只用 A、B（Clarke），不影响 FOC。
2. 电流噪声约 30 mA RMS；提高增益到 40× 或加模拟电源滤波可改善。
3. 位置环仅验证了保持精度（±0.06°），阶跃响应与带宽尚未整定。

---

## 上电注意事项

1. 固件默认 **模式 0（停机）**，上电不转；改模式需改 `DEMO_CTRL_MODE` 并重新烧录。
2. 首次测试用限流电源（8~12 V / 0.3 A）+ 小电流，确认转向与温升后再升压。
3. 串口是独占的，同一时间只能有一个上位机打开。
4. 断电顺序：先切模式 0 让输出关断，再断母线，避免电机反拖把母线抬高。

---

## 致谢与来源

| 内容 | 来源 | 说明 |
|------|------|------|
| 摆线减速器 3D 模型（`4310减速器/`） | B 站 UP 主 **C纸鸢C**：[《【适配QD4310的摆线减速器】》](https://www.bilibili.com/video/BV1QVtc68E6b) | 在其开源工程基础上修改，适配 4310 关节外形与安装孔位；**非原创**，著作权归原作者 |
| STM32G4 HAL / CMSIS | STMicroelectronics / ARM | BSD-3-Clause |
| CMSIS-DSP 预编译库 | ARM | 见 `Middlewares/Third_Party/ARM/DSP/LICENSE.txt` |

减速器模型的授权请以原作者为准。若原作者认为此处引用不当，请联系我，我会立即删除相关文件与说明。

---

## 许可证

**GNU General Public License v3.0（GPL-3.0-or-later）** —— 完整条款见 [LICENSE](LICENSE)。

这意味着：

- ✅ 可以自由使用、修改、分发，也可以**卖**（包括收费卖套件）
- ⚠️ 但**衍生的固件/设计必须同样以 GPL-3.0 开源**，不能改成闭源
- ⚠️ 分发时必须提供完整源码，并保留版权声明与协议副本
- ❌ 不允许把本项目的代码/设计拿去做**闭源的商业产品**

**商业授权**：如果你需要在闭源产品中使用（不想公开自己的修改），可以联系作者单独获取商业授权 —— 提 [Issue](https://github.com/lindong-wang/4310Driver/issues) 或通过 GitHub 私信 [@lindong-wang](https://github.com/lindong-wang)。

第三方组件遵循其原始许可：STM32 HAL / CMSIS 为 ST 与 ARM 的 BSD-3-Clause，CMSIS-DSP 预编译库见 `Middlewares/Third_Party/ARM/DSP/LICENSE.txt`。

`4310减速器/` 目录下的 3D 模型**不适用 GPL**，遵循原作者（B 站 C纸鸢C）的授权。

> 变更说明：本项目早期提交（`2c7f420` ~ `c24f32b`）曾以 MIT 发布，自本次提交起改为 GPL-3.0。使用旧版本仍受 MIT 约束。

欢迎 Issue / PR。如果这个项目对你有帮助，点个 ⭐ 就是最好的支持。






