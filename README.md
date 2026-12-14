# STM32H743 YOLOX-Nano INT8 摄像头目标检测示例

**简体中文** | [English](README.en.md)

基于 **STM32H743VIT6** 小系统板的 **OV2640 摄像头 + ST7796 LCD + YOLOX-Nano INT8** 目标检测示例。

该项目用于验证一条完整的嵌入式 AI 部署链路：

```text
OV2640 DCMI DMA
  -> 160x120 RGB565
  -> 160x160 CHW INT8
  -> YOLOX-Nano INT8 (X-CUBE-AI 8.1.0)
  -> YOLOX decode + NMS
  -> LCD 绿框 + 类别/置信度标签
```

> 当前模型是 COCO 80 类预训练 YOLOX-Nano，主要用于打通部署流程，不是专门的人脸模型。

## 博客与学习资料

- [详细项目博客（Markdown）](docs/blog_stm32h743_yolox_nano.md)
- [详细项目博客（PDF 学习版）](docs/blog_stm32h743_yolox_nano.pdf)

## 固件发布

- [v1.0.0-20261214](releases/v1.0.0-20261214/README.md)
- [GitHub Releases](https://github.com/Duanbit/STM32H743-YOLOX-Nano-INT8/releases)：当前可烧录 HEX/AXF，含版本参数和 SHA256。

## 目录导航

- [docs](docs/README.md)：博客、PDF、调试资料和媒体
- [model](model/README.md)：CubeMX 配置和 X-CUBE-AI 报告
- [User](User/README.md)：应用层代码说明
- [Projects](Projects/README.md)：Keil 工程和构建说明
- [releases](releases/README.md)：按版本归档的 HEX/AXF 固件

## 功能

- OV2640 160x120 RGB565 采集，DCMI DMA 双缓冲
- ST7796 320x480 LCD 实时显示，约 26 FPS
- YOLOX-Nano 160x160 INT8 推理
- 三尺度解码：20x20 / 10x10 / 5x5，stride 8/16/32
- NMS（IoU 0.45）
- LCD 绿色检测框
- 5x7 点阵类别标签（例如 `PERSON 18%`）
- 串口 115200 输出推理耗时和检测结果
- AI 每 20 帧运行一次，帧间保持上一次检测框

## 硬件

- MCU：STM32H743VIT6，Cortex-M7，400 MHz，2 MB Flash，1 MB SRAM
- 摄像头：OV2640，DCMI 接口
- LCD：3.5 英寸 320x480，ST7796 控制器，16-bit 8080 并口（本项目使用 GPIO bit-bang 驱动）
- 串口：CH340 USB-UART，115200
- 可选：TF/SDIO、W25Q128 QSPI Flash

摄像头/按键/LCD 引脚沿用板载接口定义，详见 `Drivers/BSP` 和 `User/main.c`。

## 接线说明

> 下面是本工程实际使用的 **MCU GPIO 映射**。如果使用板载 FPC 接口，直接把 OV2640 和 LCD 排线插到对应插座即可；如果用杜邦线转接，请按下表连接。

### 整体连接

| 模块/接口 | 连接到 |
|---|---|
| OV2640 摄像头 | 板载 `CAMERA` FPC 接口 |
| ST7796 LCD | 板载 `LCD` FPC 接口 |
| USB 串口 | 板载 CH340 USB 接口，波特率 115200 |
| 下载/调试 | 板载 SWD 接口（ST-Link） |
| 电源 | USB 5V 或板载 5V 输入，逻辑电平 3.3V |

### OV2640 摄像头

| OV2640 信号 | MCU 引脚 | 说明 |
|---|---|---|
| OV_D0 | PC6 | DCMI_D0 |
| OV_D1 | PC7 | DCMI_D1 |
| OV_D2 | PE0 | DCMI_D2 |
| OV_D3 | PE1 | DCMI_D3 |
| OV_D4 | PE4 | DCMI_D4 |
| OV_D5 | PB6 | DCMI_D5 |
| OV_D6 | PE5 | DCMI_D6 |
| OV_D7 | PE6 | DCMI_D7 |
| OV_PCLK | PA6 | DCMI_PIXCLK |
| OV_HREF | PA4 | DCMI_HSYNC |
| OV_VSYNC | PB7 | DCMI_VSYNC |
| OV_XCLK | PC13 | 摄像头主时钟输出 |
| OV_SCL | PB8 | SCCB 时钟 |
| OV_SDA | PB9 | SCCB 数据 |
| OV_RESET | PD6 | 摄像头复位 |
| OV_PWDN | PD3 | 摄像头掉电控制 |
| 3V3 | 3.3V | 摄像头模块供电 |
| GND | GND | 共地 |

### ST7796 LCD（16-bit 8080 并口，GPIO bit-bang）

控制信号：

| LCD 信号 | MCU 引脚 | 说明 |
|---|---|---|
| LCD_CS | PD7 | 片选 |
| LCD_WR | PD5 | 写使能 |
| LCD_RD | PD4 | 读使能（本工程只写，通常保持高电平） |
| LCD_RS / DC | PE3 | 命令/数据选择 |
| LCD_RST | PA8 | 复位 |
| LCD_BL | PB1 | 背光控制 |
| 3V3 | 3.3V | LCD 模块供电 |
| GND | GND | 共地 |

16 位数据总线：

| LCD 数据 | MCU 引脚 | | LCD 数据 | MCU 引脚 |
|---|---|---|---|---|
| D0 | PD14 | | D8 | PE11 |
| D1 | PD15 | | D9 | PE12 |
| D2 | PD0 | | D10 | PE13 |
| D3 | PD1 | | D11 | PE14 |
| D4 | PE7 | | D12 | PE15 |
| D5 | PE8 | | D13 | PD8 |
| D6 | PE9 | | D14 | PD9 |
| D7 | PE10 | | D15 | PD10 |

> 本项目**没有使用 FMC**，LCD 数据总线由 GPIO 直接驱动；因此不要把 LCD 接到 FMC 地址映射方式下使用。

### 串口、调试和板载外设

| 功能 | MCU 引脚 | 说明 |
|---|---|---|
| USART1_TX | PA9 | CH340 / USB 串口 |
| USART1_RX | PA10 | CH340 / USB 串口 |
| SWDIO | PA13 | ST-Link 调试 |
| SWCLK | PA14 | ST-Link 调试 |
| LED0 | PA2 | 运行指示 |
| LED1 | PA3 | 备用指示 |
| KEY0 | PA1 | 板载按键 |
| WK_UP | PA0 | 板载按键 |

> 如果修改 `Drivers/BSP` 或 `User/main.c` 中的引脚定义，需要同步检查是否与 DCMI、LCD 数据总线和串口冲突。
## 软件环境

| 组件 | 版本 |
|---|---|
| Keil MDK | 5.x |
| ARM Compiler | 6.24（AC6） |
| X-CUBE-AI | 8.1.0 |
| YOLOX | YOLOX-Nano，COCO 预训练 |
| ONNX | opset 13 |
| 量化 | ONNX Runtime 1.15.1，QDQ，INT8 |

AI 运行库：

```text
Middlewares/ST/AI/Lib/NetworkRuntime810_CM7_Keil.lib
```

X-CUBE-AI 头文件和生成模型代码：

```text
Middlewares/ST/AI/Inc/
Middlewares/ST/AI/App/
```

## 快速开始

1. 安装 Keil MDK 和 STM32H7 器件支持包。
2. 打开工程：

```text
Projects/MDK-ARM/STM32H743.uvprojx
```

3. 执行 `Project -> Rebuild all target files`。
4. 烧录 `Output/STM32H743.axf` 或对应 HEX。
5. 串口设为 `115200`，打开终端。
6. 给板子上电/复位。

正常启动输出示例：

```text
AI model created: yolox_ort115
AI time: cycles=... time=1872 ms
MAX obj=... cls=... score=... row=... class=...
DET n=1 (cand=...)
  person score=...% (x,y)-(x,y)
```

如果串口出现：

```text
MID:0
```

表示 OV2640 SCCB 没有读到 ID，程序会进入摄像头错误循环（LED 闪烁）。请检查摄像头 FPC 排线、供电和连接器。

## 模型输入/输出

### 输入

```text
shape : 160 x 160 x 3
layout: CHW（外部缓冲区按平面填充）
type  : int8
scale : 1.0
zp    : -128
公式  : q = RGB8 - 128
```

### 输出

```text
shape : 525 x 85，行主序
type  : int8
scale : 0.0222921167
zp    : -22
列    : [reg0, reg1, reg2, reg3, obj, cls0 ... cls79]
```

反量化公式：

```c
float v = (q - (-22)) * 0.0222921167f;
```

YOLOX 解码：

```c
cx = (reg0 + grid_x) * stride;
cy = (reg1 + grid_y) * stride;
w  = exp(reg2) * stride;
h  = exp(reg3) * stride;
```

## 性能

| 项目 | 数值 |
|---|---:|
| MACC | 81,082,476 |
| 权重 | 928,316 B |
| Activations | 204,800 B |
| 输入尺寸 | 160x160x3 |
| 推理时间 | 约 1.87 s @ 400 MHz |
| 实际 AI 帧率 | 约 0.5 FPS |
| 摄像头显示 | 约 26 FPS |

STM32H743 没有 NPU，81M MACC 的 INT8 模型在当前配置下属正常速度。AI 每 20 帧执行一次，推理期间 LCD 会停顿约 1.9 秒。

## 目录结构

```text
STM32H743_YOLOX_Nano_INT8/
├─ Drivers/
│  ├─ BSP/              OV2640、DCMI、LCD、LED、MPU 等板级驱动
│  ├─ CMSIS/            STM32H7 CMSIS 设备文件
│  ├─ STM32H7xx_HAL_Driver/
│  └─ SYSTEM/           sys、delay、usart 等系统代码
├─ Middlewares/
│  ├─ ST/AI/
│  │  ├─ App/           X-CUBE-AI 生成的 yolox_ort115 模型代码
│  │  ├─ Inc/           X-CUBE-AI 头文件
│  │  └─ Lib/           NetworkRuntime810_CM7_Keil.lib
│  └─ USMART/
├─ Projects/
│  └─ MDK-ARM/
│     └─ STM32H743.uvprojx
├─ User/
│  ├─ main.c            摄像头显示、LCD 驱动、检测框/标签
│  ├─ ai_yolox.c/.h     AI 初始化、输入预处理、YOLOX 解码、NMS
│  └─ ...
├─ README.md            中文 README（默认）
├─ README.en.md         英文 README
├─ THIRD_PARTY_NOTICES.md
├─ docs/               博客、PDF、调试笔记和媒体资料
│  ├─ research/
│  └─ media/
├─ model/              YOLOX_AI .ioc 与 X-CUBE-AI 分析报告
├─ releases/           按版本归档 HEX/AXF
└─ keilkill.bat
```

## 重新生成模型（可选）

X-CUBE-AI 8.1 不支持直接对 ONNX 做 INT8 量化，因此模型需要先在 PC 上用 ONNX Runtime 做 QDQ 量化，再导入 X-CUBE-AI。

大致流程：

1. YOLOX-Nano 导出 ONNX opset 13。
2. 将 Focus 的 `step=2` 切片替换为等价的 6x6 stride-2 Conv（X-CUBE-AI 8.1 不支持该切片）。
3. 用 ONNX Runtime 1.15.1 做 QDQ 静态量化，校准集使用真实场景图片。
4. 生成 X-CUBE-AI C 代码：

```bat
stm32ai generate ^
  -m yolox_nano_160_int8.onnx ^
  -t onnx ^
  -n yolox_ort115 ^
  --allocate-inputs ^
  --allocate-outputs ^
  --target stm32h7 ^
  --series stm32h7 ^
  -O time ^
  -o out
```

5. 将 `out/yolox_ort115*.c/.h` 复制到 `Middlewares/ST/AI/App/`。
6. 如果输出量化参数变化，同步修改 `User/ai_yolox.c` 中的：

```c
#define OUT_SCALE ...
#define OUT_ZP    ...
```

## 已知限制

- 预训练 COCO 模型对近距离人脸、倾斜摄像头和画面占比过大的目标置信度较低。
- 摄像头物理倾斜约 45°，当前没有做输入旋转校正。
- 推理速度约 0.5 FPS，不适合实时视频检测。
- 若需要稳定检测特定目标，建议采集当前安装方向下的数据并重新训练 YOLOX-Nano。
- 人脸/人体检测建议使用专门的人脸检测模型，而不是 COCO 通用模型。

## 第三方组件

- STM32 HAL / X-CUBE-AI runtime：STMicroelectronics
- YOLOX：Megvii，Apache-2.0
- 板级驱动参考：正点原子/ALIENTEK STM32H743 小系统板资料

详细声明见 `THIRD_PARTY_NOTICES.md`。