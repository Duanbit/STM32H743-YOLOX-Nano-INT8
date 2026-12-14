# STM32H743 YOLOX-Nano INT8 Camera Demo

[简体中文](README.md) | **English**

This repository is an end-to-end object detection demo running on an **STM32H743VIT6** board with an **OV2640 camera** and an **ST7796 320x480 LCD**.

The firmware captures 160x120 RGB565 frames through DCMI DMA, converts them into a 160x160 INT8 CHW tensor, runs a COCO-pretrained **YOLOX-Nano** model compiled with **X-CUBE-AI 8.1.0**, decodes the multi-scale YOLOX outputs, applies NMS, and draws bounding boxes with class labels on the LCD.

The INT8 ONNX model is quantized externally with **ONNX Runtime 1.15.1 QDQ** and deployed as generated X-CUBE-AI C code. On the STM32H743 at 400 MHz, one inference takes approximately **1.87 seconds**, so the demo runs the detector every 20 camera frames while keeping the camera preview live between inferences.

> The bundled model is the COCO 80-class YOLOX-Nano checkpoint. It is intended to validate the complete deployment pipeline, not as a production face or custom-object detector.

## Blog and Learning Material

- [Detailed project blog (Markdown)](docs/blog_stm32h743_yolox_nano.md)
- [Detailed project blog (PDF)](docs/blog_stm32h743_yolox_nano.pdf)

## Firmware Releases

- [v1.0.0-20261214](releases/v1.0.0-20261214/README.md)
- [GitHub Releases](https://github.com/Duanbit/STM32H743-YOLOX-Nano-INT8/releases): flashable HEX/AXF with version metadata and SHA256.

## Directory Guide

- [docs](docs/README.md): Blog, PDF, research notes and media
- [model](model/README.md): CubeMX configuration and X-CUBE-AI reports
- [User](User/README.md): Application-layer source files
- [Projects](Projects/README.md): Keil project and build instructions
- [releases](releases/README.md): Versioned HEX/AXF firmware

## Features

- OV2640 160x120 RGB565 capture with DCMI DMA double buffering
- ST7796 320x480 LCD live preview at approximately 26 FPS
- YOLOX-Nano 160x160 INT8 inference
- Three-scale decode: 20x20, 10x10 and 5x5 grids with stride 8/16/32
- NMS with IoU threshold 0.45
- Green bounding boxes on the LCD
- 5x7 bitmap class/confidence labels, for example `PERSON 18%`
- UART output at 115200 baud for inference time and detections
- AI inference every 20 frames; the last detection boxes remain visible between runs

## Hardware

- MCU: STM32H743VIT6, Cortex-M7, 400 MHz, 2 MB Flash, 1 MB SRAM
- Camera: OV2640 over DCMI
- LCD: 3.5-inch 320x480, ST7796 controller, 16-bit 8080 parallel interface (driven by GPIO bit-banging in this project)
- UART: CH340 USB-UART, 115200 baud
- Optional: TF/SDIO, W25Q128 QSPI Flash

The camera, key and LCD pins follow the board definitions; see `Drivers/BSP` and `User/main.c`.

## Wiring / Pin Assignment

> The tables below list the actual **MCU GPIO mapping** used by this project. With the board's onboard FPC connectors, simply plug the OV2640 and LCD cables into the marked connectors. If you use breakout wires instead, follow these tables.

### Connection Overview

| Module / Interface | Connect to |
|---|---|
| OV2640 camera | Onboard `CAMERA` FPC connector |
| ST7796 LCD | Onboard `LCD` FPC connector |
| USB serial | Onboard CH340 USB connector, 115200 baud |
| Flash/debug | Onboard SWD header (ST-Link) |
| Power | USB 5 V or onboard 5 V input; 3.3 V logic |

### OV2640 Camera

| OV2640 signal | MCU pin | Function |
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
| OV_XCLK | PC13 | Camera master clock output |
| OV_SCL | PB8 | SCCB clock |
| OV_SDA | PB9 | SCCB data |
| OV_RESET | PD6 | Camera reset |
| OV_PWDN | PD3 | Camera power-down |
| 3V3 | 3.3 V | Camera module supply |
| GND | GND | Common ground |

### ST7796 LCD (16-bit 8080 parallel, GPIO bit-bang)

Control signals:

| LCD signal | MCU pin | Function |
|---|---|---|
| LCD_CS | PD7 | Chip select |
| LCD_WR | PD5 | Write strobe |
| LCD_RD | PD4 | Read strobe (write-only in this project; normally held high) |
| LCD_RS / DC | PE3 | Command/data select |
| LCD_RST | PA8 | Reset |
| LCD_BL | PB1 | Backlight control |
| 3V3 | 3.3 V | LCD module supply |
| GND | GND | Common ground |

16-bit data bus:

| LCD data | MCU pin | | LCD data | MCU pin |
|---|---|---|---|---|
| D0 | PD14 | | D8 | PE11 |
| D1 | PD15 | | D9 | PE12 |
| D2 | PD0 | | D10 | PE13 |
| D3 | PD1 | | D11 | PE14 |
| D4 | PE7 | | D12 | PE15 |
| D5 | PE8 | | D13 | PD8 |
| D6 | PE9 | | D14 | PD9 |
| D7 | PE10 | | D15 | PD10 |

> This project **does not use FMC**. The LCD data bus is driven directly by GPIO, so do not use the LCD through an FMC address-mapped interface.

### UART, Debug and Onboard Peripherals

| Function | MCU pin | Notes |
|---|---|---|
| USART1_TX | PA9 | CH340 / USB serial |
| USART1_RX | PA10 | CH340 / USB serial |
| SWDIO | PA13 | ST-Link debug |
| SWCLK | PA14 | ST-Link debug |
| LED0 | PA2 | Run indicator |
| LED1 | PA3 | Auxiliary indicator |
| KEY0 | PA1 | Onboard key |
| WK_UP | PA0 | Onboard key |

> If you change pin definitions in `Drivers/BSP` or `User/main.c`, re-check for conflicts with DCMI, the LCD data bus and UART.
## Software Environment

| Component | Version |
|---|---|
| Keil MDK | 5.x |
| ARM Compiler | 6.24 (AC6) |
| X-CUBE-AI | 8.1.0 |
| YOLOX | YOLOX-Nano, COCO pretrained |
| ONNX | opset 13 |
| Quantization | ONNX Runtime 1.15.1, QDQ, INT8 |

AI runtime library:

```text
Middlewares/ST/AI/Lib/NetworkRuntime810_CM7_Keil.lib
```

X-CUBE-AI headers and generated model code:

```text
Middlewares/ST/AI/Inc/
Middlewares/ST/AI/App/
```

## Quick Start

1. Install Keil MDK and the STM32H7 device support pack.
2. Open the project:

```text
Projects/MDK-ARM/STM32H743.uvprojx
```

3. Run `Project -> Rebuild all target files`.
4. Flash `Output/STM32H743.axf` or the generated HEX file.
5. Open the UART terminal at `115200` baud.
6. Power-cycle or reset the board.

Expected startup output:

```text
AI model created: yolox_ort115
AI time: cycles=... time=1872 ms
MAX obj=... cls=... score=... row=... class=...
DET n=1 (cand=...)
  person score=...% (x,y)-(x,y)
```

If the UART prints:

```text
MID:0
```

the OV2640 SCCB ID could not be read and the firmware enters the camera error loop (LED blinking). Check the camera FPC cable, power supply and connector.

## Model Input/Output

### Input

```text
shape : 160 x 160 x 3
layout: CHW (external buffer filled plane-by-plane)
type  : int8
scale : 1.0
zp    : -128
formula: q = RGB8 - 128
```

### Output

```text
shape : 525 x 85, row-major
type  : int8
scale : 0.0222921167
zp    : -22
columns: [reg0, reg1, reg2, reg3, obj, cls0 ... cls79]
```

Dequantization:

```c
float v = (q - (-22)) * 0.0222921167f;
```

YOLOX decode:

```c
cx = (reg0 + grid_x) * stride;
cy = (reg1 + grid_y) * stride;
w  = exp(reg2) * stride;
h  = exp(reg3) * stride;
```

## Performance

| Item | Value |
|---|---:|
| MACC | 81,082,476 |
| Weights | 928,316 B |
| Activations | 204,800 B |
| Input size | 160x160x3 |
| Inference time | approximately 1.87 s @ 400 MHz |
| Effective AI frame rate | approximately 0.5 FPS |
| Camera preview | approximately 26 FPS |

The STM32H743 has no NPU; 81M MACC with INT8 is expected to be slow in this configuration. The detector runs every 20 frames, so the LCD pauses for about 1.9 seconds during each inference.

## Directory Structure

```text
STM32H743_YOLOX_Nano_INT8/
├─ Drivers/
│  ├─ BSP/              Board drivers: OV2640, DCMI, LCD, LED, MPU, etc.
│  ├─ CMSIS/            STM32H7 CMSIS device files
│  ├─ STM32H7xx_HAL_Driver/
│  └─ SYSTEM/           sys, delay, usart and other system code
├─ Middlewares/
│  ├─ ST/AI/
│  │  ├─ App/           X-CUBE-AI generated yolox_ort115 model code
│  │  ├─ Inc/           X-CUBE-AI headers
│  │  └─ Lib/           NetworkRuntime810_CM7_Keil.lib
│  └─ USMART/
├─ Projects/
│  └─ MDK-ARM/
│     └─ STM32H743.uvprojx
├─ User/
│  ├─ main.c            Camera display, LCD driver, boxes and labels
│  ├─ ai_yolox.c/.h     AI init, preprocessing, YOLOX decode and NMS
│  └─ ...
├─ README.md            Chinese README (default)
├─ README.en.md         English README
├─ THIRD_PARTY_NOTICES.md
├─ docs/               Blog, PDF, research notes and media
│  ├─ research/
│  └─ media/
├─ model/              YOLOX_AI .ioc and X-CUBE-AI reports
├─ releases/           Versioned HEX/AXF releases
└─ keilkill.bat
```

## Regenerating the Model (Optional)

X-CUBE-AI 8.1 cannot quantize an ONNX model directly, so the model must first be quantized with ONNX Runtime QDQ on a PC and then imported into X-CUBE-AI.

Typical flow:

1. Export YOLOX-Nano to ONNX opset 13.
2. Replace the Focus `step=2` slicing with an equivalent 6x6 stride-2 Conv (X-CUBE-AI 8.1 does not support the slice).
3. Perform QDQ static quantization with ONNX Runtime 1.15.1 using real-scene calibration images.
4. Generate X-CUBE-AI C code:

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

5. Copy `out/yolox_ort115*.c/.h` into `Middlewares/ST/AI/App/`.
6. If the output quantization parameters change, update the following in `User/ai_yolox.c`:

```c
#define OUT_SCALE ...
#define OUT_ZP    ...
```

## Known Limitations

- The pretrained COCO model has low confidence for close-up faces, tilted camera views and objects that fill most of the frame.
- The camera is physically tilted by about 45 degrees; no input rotation correction is currently applied.
- Inference runs at approximately 0.5 FPS, which is not suitable for real-time video detection.
- For reliable detection of custom targets, collect data in the actual installation orientation and retrain YOLOX-Nano.
- For face or person detection, use a dedicated face/person detector instead of the generic COCO model.

## Third-Party Components

- STM32 HAL / X-CUBE-AI runtime: STMicroelectronics
- YOLOX: Megvii, Apache-2.0
- Board drivers reference: ALIENTEK / 正点原子 STM32H743 small system board materials

See `THIRD_PARTY_NOTICES.md` for details.