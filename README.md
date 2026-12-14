# STM32H743 YOLOX-Nano INT8 Camera Demo

## Overview (English)

This repository is an end-to-end object detection demo running on an **STM32H743VIT6** board with an **OV2640 camera** and an **ST7796 320x480 LCD**.

The firmware captures 160x120 RGB565 frames through DCMI DMA, converts them into a 160x160 INT8 CHW tensor, runs a COCO-pretrained **YOLOX-Nano** model compiled with **X-CUBE-AI 8.1.0**, decodes the multi-scale YOLOX outputs, applies NMS, and draws bounding boxes with class labels on the LCD.

The INT8 ONNX model is quantized externally with **ONNX Runtime 1.15.1 QDQ** and deployed as generated X-CUBE-AI C code. On the STM32H743 at 400 MHz, one inference takes approximately **1.87 seconds**, so the demo runs the detector every 20 camera frames while keeping the camera preview live between inferences.

> The bundled model is the COCO 80-class YOLOX-Nano checkpoint. It is intended to validate the complete deployment pipeline, not as a production face or custom-object detector.

**Highlights**

- OV2640 DCMI DMA double-buffer capture at 160x120 RGB565
- ST7796 LCD live preview at approximately 26 FPS
- YOLOX-Nano INT8 inference with 81M MACC
- Three-scale YOLOX decode: 20x20, 10x10 and 5x5 grids
- NMS and on-LCD bounding boxes with class/confidence labels
- UART debug output for inference time and detections
- Compact 5x7 bitmap font rendered directly by the LCD driver

---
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

---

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

---

## 硬件

- MCU：STM32H743VIT6，Cortex-M7，400 MHz，2 MB Flash，1 MB SRAM
- 摄像头：OV2640，DCMI 接口
- LCD：3.5 英寸 320x480，ST7796 控制器，16-bit 8080 并口（本项目使用 GPIO bit-bang 驱动）
- 串口：CH340 USB-UART，115200
- 可选：TF/SDIO、W25Q128 QSPI Flash

摄像头/按键/LCD 引脚沿用板载接口定义，详见 `Drivers/BSP` 和 `User/main.c`。

---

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

---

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
OUT q range ...
MAX obj=... cls=... score=... row=... class=...
DET n=1 (cand=...)
  person score=...% (x,y)-(x,y)
```

如果串口出现：

```text
MID:0
```

表示 OV2640 SCCB 没有读到 ID，程序会进入摄像头错误循环（LED 闪烁）。请检查摄像头 FPC 排线、供电和连接器。

---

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

---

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

---

## 目录结构

```text
Camera_LCD_Display/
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
├─ README.md
├─ THIRD_PARTY_NOTICES.md
└─ keilkill.bat
```

---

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

---

## 已知限制

- 预训练 COCO 模型对近距离人脸、倾斜摄像头和画面占比过大的目标置信度较低。
- 摄像头物理倾斜约 45°，当前没有做输入旋转校正。
- 推理速度约 0.5 FPS，不适合实时视频检测。
- 若需要稳定检测特定目标，建议采集当前安装方向下的数据并重新训练 YOLOX-Nano。
- 人脸/人体检测建议使用专门的人脸检测模型，而不是 COCO 通用模型。

---

## 第三方组件

- STM32 HAL / X-CUBE-AI runtime：STMicroelectronics
- YOLOX：Megvii，Apache-2.0
- 板级驱动参考：正点原子/ALIENTEK STM32H743 小系统板资料

详细声明见 `THIRD_PARTY_NOTICES.md`。