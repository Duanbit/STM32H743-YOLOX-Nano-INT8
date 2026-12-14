# 从 0 到 1：在 STM32H743 上部署 YOLOX-Nano INT8 摄像头目标检测
 
> 项目复盘 / 嵌入式 AI 学习笔记
> 仓库：https://github.com/Duanbit/STM32H743-YOLOX-Nano-INT8
> 硬件：STM32H743VIT6 小系统板 + OV2640 + ST7796 320x480 LCD
 
---
 
## 摘要
 
这篇文章记录一个完整的嵌入式视觉项目：在没有任何 NPU 的 STM32H743VIT6 上，把 OV2640 摄像头采集的图像送进 YOLOX-Nano INT8 模型，完成 YOLOX 三尺度解码和 NMS，最后在 ST7796 LCD 上画出检测框和类别标签。
 
项目本身不是为了做一个商业级人脸识别产品，而是为了把下面这条链路真正跑通：
```text
OV2640 DCMI DMA
  -> 160x120 RGB565
  -> 160x160 CHW INT8
  -> YOLOX-Nano INT8 (X-CUBE-AI 8.1.0)
  -> YOLOX decode + NMS
  -> LCD box + class/confidence label
```

最终结果：摄像头预览约 26 FPS；单次 INT8 推理约 1.87 秒；模型 81,082,476 MACC；权重 928,316 B，activations 204,800 B；dog.jpg 测试图可以检测到 `bicycle`，置信度约 81%；实际摄像头可以画出绿色检测框和 `PERSON 18%` 这样的标签。

因为 H743 没有 NPU，AI 每 20 帧运行一次，推理期间 LCD 会停顿约 1.9 秒。
 
这篇文章不仅写"怎么成功"，也会写"哪里失败过、为什么失败、最后怎么定位"。对学习嵌入式 AI 的人来说，踩坑过程往往比最后的 demo 更有价值。

---

## 1. 项目目标与背景

### 1.1 为什么选 STM32H743

STM32H743VIT6 是 Cortex-M7 内核，最高 400 MHz，拥有 2 MB Flash 和约 1 MB SRAM，外设包括 DCMI、DMA、SDMMC、QSPI、FMC 等。它非常适合做摄像头采集、LCD 显示、电机/传感器控制和轻量级 CMSIS-NN / X-CUBE-AI 推理。

但它没有 NPU。对于 YOLOX-Nano 这种 81M MACC 的模型，纯 CPU 推理会明显偏慢，这也是本项目最核心的性能限制。

### 1.2 为什么选 YOLOX-Nano

YOLOX 是旷视（Megvii）开源的 anchor-free 目标检测模型。YOLOX-Nano 是其中最小的版本之一：参数量约 0.9M，输入可以缩到 160x160，COCO 80 类预训练权重可直接下载，输出是三个尺度的密集预测，适合练习解码和 NMS。

选择它有三个现实原因：第一，用户没有自己的训练数据，先用公开预训练模型验证部署链路；第二，YOLOX-Nano 足够小，能在 H743 上跑起来；第三，X-CUBE-AI 对 ONNX 的支持相对成熟，配合 QDQ 量化可以生成 INT8 C 模型。

### 1.3 最终要验证什么

本项目真正要验证的不是"模型在 PC 上能不能识别"，而是：ONNX 模型能不能被 X-CUBE-AI 8.1 接受；INT8 量化后的模型能不能在板子上正确推理；摄像头 RGB565 图像能不能正确转换成模型输入；YOLOX 的 525x85 输出能不能在 C 里解码；NMS 和 LCD 画框能不能实时工作；出现问题时能不能定位到量化、布局、缓存、栈还是硬件。

---

## 2. 硬件平台与接线

主要硬件如下：

| 部件 | 型号/规格 |
|---|---|
| MCU | STM32H743VIT6，Cortex-M7 400 MHz，2 MB Flash，约 1 MB SRAM |
| 摄像头 | OV2640，DCMI 接口，RGB565 输出 |
| LCD | 3.5 英寸 320x480，ST7796 控制器，16-bit 8080 并口 |
| 串口 | CH340 USB-UART，115200 |
| 调试 | SWD，ST-Link |
| 电源 | USB 5V 或板载 5V，逻辑 3.3V |

### 2.1 摄像头接线

| OV2640 信号 | MCU 引脚 | 功能 |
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
| 3V3 | 3.3V | 摄像头供电 |
| GND | GND | 共地 |

如果是板载 FPC 接口，直接把 OV2640 排线插到 `CAMERA` 座即可；用杜邦线转接时按上表连接。

### 2.2 LCD 接线

| LCD 信号 | MCU 引脚 | 功能 |
|---|---|---|
| LCD_CS | PD7 | 片选 |
| LCD_WR | PD5 | 写使能 |
| LCD_RD | PD4 | 读使能，本工程只写通常拉高 |
| LCD_RS / DC | PE3 | 命令/数据选择 |
| LCD_RST | PA8 | 复位 |
| LCD_BL | PB1 | 背光控制 |
| 3V3 | 3.3V | LCD 供电 |
| GND | GND | 共地 |

16 位数据总线：

| LCD 数据 | MCU 引脚 | LCD 数据 | MCU 引脚 |
|---|---|---|---|
| D0 | PD14 | D8 | PE11 |
| D1 | PD15 | D9 | PE12 |
| D2 | PD0 | D10 | PE13 |
| D3 | PD1 | D11 | PE14 |
| D4 | PE7 | D12 | PE15 |
| D5 | PE8 | D13 | PD8 |
| D6 | PE9 | D14 | PD9 |
| D7 | PE10 | D15 | PD10 |

> 重点：本项目没有使用 FMC，而是用 GPIO bit-bang 驱动 8080 并口。原因不是 FMC 不能用，而是这块板/这个工程的 LCD 接线和 FMC 地址映射没有匹配成功，最后用 BSRR 批量置位的方式做到了足够快的全屏刷新。

### 2.3 串口与调试

| 功能 | MCU 引脚 | 说明 |
|---|---|---|
| USART1_TX | PA9 | CH340 串口 |
| USART1_RX | PA10 | CH340 串口 |
| SWDIO | PA13 | ST-Link |
| SWCLK | PA14 | ST-Link |
| LED0 | PA2 | 运行指示 |
| LED1 | PA3 | 备用指示 |
| KEY0 | PA1 | 板载按键 |
| WK_UP | PA0 | 板载按键 |

---

## 3. 系统架构

数据流如下：

```text
OV2640
  -> DCMI 8-bit parallel
  -> DMA1 Stream1 double buffer
  -> g_frame_buf[2][160*120] RGB565
  -> LCD display (2x scale, centered)
  -> CHW int8 input (160x160x3)
  -> YOLOX-Nano INT8
  -> output 525x85 int8
  -> decode / NMS
  -> LCD green boxes + labels
```

主循环只有一件事：采集一帧、显示一帧、偶尔跑一次 AI。

```c
while (1)
{
    if (camera_capture())
    {
        display_camera_frame(g_frame_buf[g_frame_index]);
        if (g_ai_det_count > 0)
        {
            draw_ai_boxes(g_ai_dets, g_ai_det_count);
        }
        g_frames_displayed++;
        if ((g_frames_displayed % 20U) == 0U)
        {
            g_ai_det_count = ai_yolox_detect_frame(g_frame_buf[g_frame_index], g_ai_dets, 10);
        }
    }
}
```

AI 一次要 1.87 秒，如果每帧都跑，LCD 会完全卡住。所以采用"每 20 帧跑一次 AI、检测框持久显示"的策略：平时摄像头预览实时刷新；AI 运行的那一帧暂停约 1.9 秒；下一次 AI 之前，上一帧检测框继续画在屏幕上。

---

## 4. 摄像头采集：DCMI + DMA 双缓冲

OV2640 初始化顺序：

```c
ov2640_init();
ov2640_rgb565_mode();
ov2640_outsize_set(160, 120);
dcmi_init();
```

OV2640 通过 SCCB 配置寄存器。SCCB 本质上类似 I2C，使用 SCL=PB8、SDA=PB9。如果 SCCB 读不到 ID，程序会打印 `MID:0` 并进入摄像头错误循环。这个错误在实际调试中真实出现过，最后发现是摄像头 FPC 排线接触问题，重新插紧后恢复。

DCMI 配置为 8 位数据、硬件同步、RGB565。DMA 使用 DMA1 Stream1、外设到内存、双缓冲、半字对齐、循环模式。核心调用：

```c
dcmi_dma_init((uint32_t)g_frame_buf[0], (uint32_t)g_frame_buf[1],
               CAM_PIXELS, DMA_MDATAALIGN_HALFWORD, DMA_MINC_ENABLE);
dcmi_start();
```

双缓冲让 DMA 写 A 缓冲区时，CPU 可以读 B 缓冲区，减少画面撕裂。摄像头预览实测约 26 FPS，133 帧约 5 秒，0 次超时。

---

## 5. LCD 显示：GPIO bit-bang 驱动 ST7796

ST7796 是 16-bit 8080 并口。理论上可以用 FMC 把 LCD 映射成地址空间，写入非常快。但本项目的板级连接和 FMC 地址映射一直没有稳定跑通，最后改成了 GPIO 直接驱动。

GPIO 方案的关键是：用 `GPIOD->BSRR` 和 `GPIOE->BSRR` 一次性更新 16 位数据；用 256 项查找表把 8 位数据转换成 BSRR 的置位/复位掩码；整帧填充时 CS 一直保持低电平；WR 用 BSRR 快速翻转。

摄像头是 160x120，LCD 是 320x480。工程里把 160x120 放大 2 倍，显示在 320x240 的区域，并垂直居中到 y=120..359。源码中用 `row[CAM_W - 1 - x]` 做水平镜像，符合自拍视角；不垂直翻转，`SHIFT_X=0`、`SHIFT_Y=0`。

LCD 上还叠加了白色边框和红色十字线。实测全屏刷新很快，摄像头预览约 26 FPS。

---

## 6. YOLOX-Nano 原理

YOLOX 和传统 YOLO 的主要区别：anchor-free，不再依赖预设 anchor；Decoupled head，分类和回归分开；SimOTA 动态标签分配（训练阶段）；推理输出为三个尺度的密集预测。

本项目输入是 `1 x 3 x 160 x 160`，输出是 `1 x 525 x 85`。525 的来源：20x20=400（stride 8），10x10=100（stride 16），5x5=25（stride 32），总计 525。每个输出行是 `[reg0, reg1, reg2, reg3, obj, cls0 ... cls79]`。

解码公式：

```c
cx = (reg0 + grid_x) * stride;
cy = (reg1 + grid_y) * stride;
w  = exp(reg2) * stride;
h  = exp(reg3) * stride;
score = objectness * class_score;
```

然后做 NMS，IoU 大于 0.45 的同类框被抑制。

---

## 7. 从 PyTorch 到 ONNX

YOLOX 官方脚本默认导出 ONNX。实际遇到了两个问题：新版 PyTorch 默认使用 dynamo 导出，强制 opset 18；X-CUBE-AI 8.1 只支持 ONNX opset 7~13。解决方式是使用旧导出路径 `dynamo=False`，强制 opset 11 或 13，并关闭 external data。

YOLOX 的 Focus 层使用 `step=2` 的切片，把 160x160 图像切成 4 个 80x80 子图。X-CUBE-AI 8.1 分析时报错：`NOT IMPLEMENTED: Only step=1 is supported for each axis: [2]`。解决方案是用等价的 6x6、stride=2 卷积替换 Focus 切片。

替换后验证结果：原始输出 shape (1,525,85)，替换输出 shape (1,525,85)，max abs diff 0.000144，mean abs diff 3.2e-7。这说明替换在数值上等价，可以继续量化。

X-CUBE-AI 8.1 本身不能直接对 ONNX 做 INT8 量化，只能导入 TFLite 量化模型或已带 QDQ 节点的 ONNX。因此流程变成：PyTorch -> float ONNX -> ONNX Runtime QDQ 静态量化 -> X-CUBE-AI 导入/分析/生成 C 代码。

---

## 8. INT8 量化与校准：整个项目最关键的坑

最初使用 ONNX Runtime 1.32 生成 QDQ 模型，X-CUBE-AI 分析时报：`INTERNAL ERROR: Setting scale, zero, and quantizer must be set at the same time`。尝试 per_channel=False、QOperator 格式、清理 ONNX domain 都不行，最后定位为 X-CUBE-AI 8.1 对 ONNX Runtime 1.32 生成的 QDQ 兼容性不好。改用 ONNX Runtime 1.15.1 后分析成功。

第一次成功生成的量化模型在 PC 上就跑不出检测结果，max obj=0、max score=0。一开始怀疑是 STM32 输入布局问题，但用同一张 dog.jpg 在 PC 上跑量化 ONNX，objectness 也全是 0。说明问题不在板子，而在量化模型本身。

继续检查中间节点发现：obj_preds 的输入激活 scale 是 0.222，这个 scale 太粗，导致 obj 分支输出被量化误差压成负值，sigmoid 后全部接近 0。根因是校准集不代表真实场景，激活范围估计严重偏大。

改用真实图片做校准集：dog.jpg、demo.png、sunjian.png，以及裁剪、翻转、不同尺度，共 22 张样本。重新用 ONNX Runtime 1.15.1 做 QDQ 量化后，PC 上 max obj=0.9678，bicycle score=0.8646。

板子上 dog 测试图也能检测到：`bicycle score=81% box=(22,19)-(119,114)`。PC 期望框约 `bicycle score≈86% box≈(23,21)-(118,114)`，框几乎一致，证明量化和解码链路正确。

校准经验：校准图片必须来自真实摄像头场景；不要用纯随机噪声校准；类别、光照、距离、遮挡要尽量覆盖实际使用场景；量化后一定要先在 PC 上验证，再上板；关注中间层 scale，不只看最终输出。

---

## 9. X-CUBE-AI 8.1 部署

最终量化模型分析结果：MACC 81,082,476；权重 928,316 B；Activations 204,800 B；输入 int8、160x160x3；输出 int8、525x85。生成运行库 `NetworkRuntime810_CM7_Keil.lib`，模型代码在 `Middlewares/ST/AI/App`。

最终模型输入参数：shape=160x160x3，layout=CHW，type=int8，scale=1.0，zp=-128，q=RGB8-128。输出参数：shape=525x85，type=int8，scale=0.0222921167，zp=-22。反量化公式为 `float v = (q - (-22)) * 0.0222921167f;`。

CubeMX 里的 Compression 选项（None/Lossless/Low/Medium/High）是权重复压缩，不是 INT8 量化，不要混淆。

第一次在板子上创建网络时报：`AI create failed: type=51 code=65`，对应 type=0x33 AI_ERROR_CREATE_FAILED，code=0x41 AI_ERROR_CODE_LOCK。原因是 X-CUBE-AI 运行库每次调用 AI API 都会检查 STM32 CRC 外设，如果 CRC 时钟没有使能就返回 LOCK。解决：`__HAL_RCC_CRC_CLK_ENABLE();`。

加入检测函数后又出现 `AI create failed: type=16 code=16` 和 `AI run failed`。原因是 `ai_yolox_detect_frame()` 里有一个 `ai_yolox_det_t cand[64]` 的局部数组，约 1.5 KB 栈；启动文件默认栈只有 2 KB，AI 运行库本身也要用栈，直接溢出，把网络句柄和 `s_inited` 踩坏。解决：候选框数组改成 static，Stack_Size 从 0x800 增加到 0x4000（16 KB）。

---

## 10. 固件中的 AI 实现

AI 初始化时先开 CRC 时钟，再传入激活缓冲区和权重数组：`ai_yolox_ort115_create_and_init(&s_network, activations, weights)`。激活缓冲区必须 32 字节对齐，权重必须指向生成的权重数组。

模型输入是 CHW，不是 HWC。最终代码按三个平面填写：位置 `pos = my*160+mx`，红通道写到 `0*25600+pos`，绿通道写到 `1*25600+pos`，蓝通道写到 `2*25600+pos`。摄像头 160x120 到模型 160x160 需要上下各补 20 行黑边，同时做水平镜像和 LCD 显示方向一致。

一开始按 HWC 填 `p[0]=r,p[1]=g,p[2]=b`，dog 测试图完全检测不到，PROBE HWC/row-major 的 max_obj 只有 2%。改成 CHW 后立即恢复：PROBE CHW/row-major 的 max_obj=95%，bicycle score=81%。结论：不要只看模型报告里的 shape 就猜布局，必须用一张已知图片做对照实验。

推理计时使用 Cortex-M7 的 DWT CYCCNT：先使能 TRCENA 和 CYCCNTENA，记录运行前后的 cycles。实测约 748,000,000 cycles，换算约 1870 ms，和 400 MHz 主频吻合。

输出解码分三个尺度：grid_sz={20,10,5}，strides={8,16,32}。每一行先算 objectness，再找 80 类里最大分类分数，`score=obj*class_score`。回归量按 `cx=(reg0+gx)*stride`、`cy=(reg1+gy)*stride`、`w=exp(reg2)*stride`、`h=exp(reg3)*stride` 解码。

NMS 先按分数从高到低排序，再用 IoU 0.45 抑制同类重叠框，保证同一物体只保留一个框。

---

## 11. LCD 检测框与标签

模型输入是 160x160，摄像头区域是 160x120，上下各补 20 行。映射到 LCD：`lcd_x0=2*model_x0`、`lcd_x1=2*model_x1`、`lcd_y0=120+2*(model_y0-20)`、`lcd_y1=120+2*(model_y1-20)`。

第一次检测到 person 18% 时，框是 (0,120)-(318,359)，绿色矩形正好画在白色边框位置，肉眼看不出。解决：把框向内缩进 3 像素。

LCD 面板的 X 扫描方向和普通坐标系相反，第一次画出来的文字是左右反的，而且跑到右边。解决：文字按镜像方式画，从物理左边缘开始反向排列字符，每个字符内部也镜像列顺序。标签使用 5x7 点阵字体，代码内置于 main.c，不依赖外部字库。最终 LCD 上显示 PERSON 18%。

---

## 12. 性能分析与瓶颈

实测数据：CPU Cortex-M7 400 MHz；MACC 81,082,476；权重 928,316 B；Activations 204,800 B；单次推理约 1.87 秒；AI 帧率约 0.5 FPS；摄像头预览约 26 FPS；检测频率每 20 帧一次。

为什么这么慢？原因很直接：H743 没有 NPU；81M MACC 对 Cortex-M7 是很大的计算量；INT8 虽然比 FP32 快，但仍然受限于 CPU 算力和内存带宽；卷积、depthwise、sigmoid、量化/反量化都有开销。

又尝试用 X-CUBE-AI 的 -O time 重新生成，balanced 约 1870 ms，time 约 1872 ms，几乎无差别，说明这个模型在当前工具链和配置下已经接近 CPU 推理极限。可选的提速方向：输入降到 128x128（约 1.2 s）、96x96（约 0.7 s）、只检测 ROI、提高主频到 480 MHz、换带 NPU 的 MCU、减少检测频率。

---

## 13. 工程复现指南

目录包括 Drivers（BSP、CMSIS、HAL、SYSTEM）、Middlewares（ST/AI、USMART）、Projects/MDK-ARM/STM32H743.uvprojx、User/main.c 和 User/ai_yolox.c/.h。

编译烧录步骤：安装 Keil MDK 和 STM32H7 器件包；打开工程；选择 ARM Compiler 6.24；执行 Rebuild all；烧录；串口 115200；复位。

常见问题：MID:0 说明 OV2640 SCCB 无响应，重新插紧 FPC、检查供电；AI create failed type=51 code=65 检查 CRC 时钟；AI create failed type=16 code=16 检查栈和内存；检测全 0 用 dog 图做 HWC/CHW 对照并重新校准；文字左右反要按 LCD 扫描方向镜像；满屏框看不见要把框向内缩进。

---

## 14. 这个项目最大的收获

模型部署不是"导出 ONNX 就结束"。真正的工作量在算子兼容性、量化校准、张量布局、内存和栈、外设时钟、坐标映射、显示方向、实际场景适配。

一定要做"已知输入对照实验"。dog.jpg 测试图是本项目最重要的调试工具。没有它，就很难判断问题出在模型、量化、输入布局、输出布局、解码还是 LCD。建议所有嵌入式 AI 项目都准备一张"已知能检测"的测试图，并在 PC 和板子上对比输出。

量化模型要先在 PC 验证，不要在板子上调试一个 PC 上就已经错误的量化模型。每次修改模型后记录 MACC、权重、activations、输入/输出 scale/zp、单次推理 cycles 和实际帧率。

---

## 15. 后续可以怎么继续

如果目标是检测特定物体（人脸、瓶子、工具、车辆等），COCO 预训练模型并不合适。建议用板子采集实际安装方向下的图片，做 YOLO 格式标注，训练 YOLOX-Nano 或更小的模型，再用当前流程重新量化、生成 C 代码。

摄像头物理倾斜约 45 度，可以在输入预处理时旋转图像，检测框再反变换回 LCD 坐标；也可以直接采集倾斜方向的数据训练。将输入从 160x160 降到 96x96/128x128，可以明显减少 MACC，代价是小目标精度下降。

如果这个项目要从"演示"走向"可用"，最直接的硬件升级是 STM32N6：Cortex-M55 最高 800 MHz，Neural-ART NPU 最高 600 GOPS，约 4.2 MB SRAM，无内部 Flash，需要外部 XSPI Flash。开发评估建议 STM32N6570-DK，量产可考虑 STM32N657X0。注意 N6 不能用当前 X-CUBE-AI 8.1 直接部署，需要支持 Neural-ART 的 ST Edge AI 工具链。

---

## 16. 总结

这个项目的价值不在于"在 MCU 上跑了一个 YOLO"这句话本身，而在于完整地走过了硬件接线、摄像头驱动、DMA 双缓冲、LCD 驱动、YOLOX 原理、ONNX 导出、Focus 替换、INT8 QDQ 量化、校准集、X-CUBE-AI 生成、CRC/栈/布局调试、YOLOX 解码、NMS、LCD 框和标签。

最终它能在 STM32H743 上完成一次完整的目标检测，虽然速度只有约 0.5 FPS，但链路是通的，问题定位方法是可复用的。对学习嵌入式 AI 来说，这比"在 PC 上跑通一个 YOLO demo"有意义得多。

---

## 附录：关键参数速查

- MCU: STM32H743VIT6
- CPU: Cortex-M7 400 MHz
- Camera: OV2640 160x120 RGB565
- LCD: ST7796 320x480 16-bit 8080
- Model: YOLOX-Nano COCO 80 classes
- Input: 160x160x3, CHW, int8, scale=1.0, zp=-128
- Output: 525x85, int8, scale=0.0222921167, zp=-22
- MACC: 81,082,476
- Weights: 928,316 B
- Activations: 204,800 B
- Inference: ~1.87 s @ 400 MHz
- Display: ~26 FPS
- AI cadence: every 20 frames
- Repo: https://github.com/Duanbit/STM32H743-YOLOX-Nano-INT8

---

## 附录 B：关键代码拆解

### B.1 AI 初始化

```c
__HAL_RCC_CRC_CLK_ENABLE();
const ai_handle activations[] = { AI_HANDLE_PTR(s_ai_activations) };
const ai_handle weights[] = { AI_HANDLE_PTR(s_yolox_ort115_weights_array_u64) };
ai_yolox_ort115_create_and_init(&s_network, activations, weights);
```

### B.2 CHW 输入预处理

```c
int pos = my * 160 + mx;
s_in_data[0 * 25600 + pos] = (int8_t)(r8 - 128);
s_in_data[1 * 25600 + pos] = (int8_t)(g8 - 128);
s_in_data[2 * 25600 + pos] = (int8_t)(b8 - 128);
```

### B.3 YOLOX 解码

```c
float obj = (row[4] - OUT_ZP) * OUT_SCALE;
int best = argmax(row[5..84]);
float score = obj * best_score;
float cx = (reg0 + gx) * stride;
float cy = (reg1 + gy) * stride;
float w  = expf(reg2) * stride;
float h  = expf(reg3) * stride;
```

### B.4 NMS

```c
if (det_iou(&cand[i], &dets[j]) > 0.45f)
{
    keep = 0;
    break;
}
```

---

## 附录 C：调试时间线

| 阶段 | 问题 | 定位/解决 |
|---|---|---|
| ONNX 导出 | 新版 PyTorch 强制 opset 18 | 使用 dynamo=False，强制 opset 13 |
| X-CUBE-AI 分析 | Focus step=2 不支持 | 用 6x6 stride-2 Conv 替换 |
| QDQ 导入 | ORT 1.32 生成模型内部错误 | 改用 ONNX Runtime 1.15.1 |
| PC 验证 | 量化模型 objectness 全 0 | 检查中间层 scale，重新用真实图片校准 |
| 板级启动 | AI create failed type=51 code=65 | 开 CRC 外设时钟 |
| 输入布局 | HWC 检测不到，CHW 正常 | 用 dog 图做 HWC/CHW 对照实验 |
| 稳定性 | AI create failed type=16 code=16 | 检测数组改 static，栈从 2 KB 增到 16 KB |
| 性能 | 单次推理约 1.87 秒 | 确认无 NPU，降低检测频率 |
| LCD 显示 | 满屏框被白色边框盖住 | 框向内缩进 3 像素 |
| LCD 文字 | 文字左右反、位置在右边 | 按面板 X 扫描方向镜像绘制 |
| 摄像头 | 串口打印 MID:0 | 重新插紧 OV2640 FPC 排线 |

---

## 附录 D：学习路线与下一步清单

### D.1 推荐学习顺序

1. 先跑通摄像头 DCMI + DMA，能用 LCD 显示实时图像；
2. 学 YOLOX 的输出结构，用 PC 写一遍 decode/NMS；
3. 学 ONNX 导出和 QDQ 量化，先保证 PC 结果正确；
4. 用 X-CUBE-AI 分析模型，记录 MACC、权重、activations；
5. 在板子上先跑通固定测试图，再接摄像头；
6. 最后再考虑自定义数据集、旋转校正和 NPU 平台。

### D.2 从 H743 迁移到 STM32N6 的检查清单

- 确认使用支持 Neural-ART 的 ST Edge AI 工具链，而不是 X-CUBE-AI 8.1；
- 准备外部 XSPI Flash，N6 没有内部 Flash；
- 重新校准 INT8 模型，N6 的 NPU 量化流程可能与 H7 CPU 内核不同；
- 评估开发板 STM32N6570-DK 和量产芯片 STM32N657X0 的价格/供货；
- 先用同一张 dog.jpg 验证 PC、N6 和 H743 三端输出一致，再上摄像头。
