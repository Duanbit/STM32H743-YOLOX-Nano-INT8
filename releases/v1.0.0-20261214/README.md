# STM32H743 YOLOX-Nano INT8 固件 v1.0.0-20261214

## 下载

> 固件二进制作为 GitHub Release 附件发布，不存放在 Git 仓库。

- [GitHub Release](https://github.com/Duanbit/STM32H743-YOLOX-Nano-INT8/releases/tag/v1.0.0-20261214)
- [HEX 固件](https://github.com/Duanbit/STM32H743-YOLOX-Nano-INT8/releases/download/v1.0.0-20261214/STM32H743_YOLOX_Nano_INT8.hex)
- [AXF 固件](https://github.com/Duanbit/STM32H743-YOLOX-Nano-INT8/releases/download/v1.0.0-20261214/STM32H743_YOLOX_Nano_INT8.axf)
- [SHA256SUMS.txt](https://github.com/Duanbit/STM32H743-YOLOX-Nano-INT8/releases/download/v1.0.0-20261214/SHA256SUMS.txt)

## 版本信息

| 项目 | 内容 |
|---|---|
| 固件版本 | `v1.0.0-20261214` |
| 目标板 | STM32H743VIT6 小系统板 V1.1 |
| 编译日期 | 2026-12-14 16:40 |
| 构建基线提交 | `f56cfb3` |
| 当前仓库 HEAD | `dbefe29`（后续仅文档和 Keil 工程元数据变化） |
| HEX 基地址 | `0x08000000` |
| 串口波特率 | `115200` |
| AI 推理周期 | 每 20 帧一次 |
| 单次 AI 推理 | 约 1.87 秒 @ 400 MHz |

## 模型参数

| 项目 | 内容 |
|---|---|
| 模型 | YOLOX-Nano，COCO 80 类 |
| 输入 | `160x160x3`，CHW，INT8 |
| 输入 scale / zp | `1.0` / `-128` |
| 输入公式 | `q = RGB8 - 128` |
| 输出 | `525x85`，INT8 |
| 输出 scale / zp | `0.0222921167` / `-22` |
| MACC | `81,082,476` |
| 权重 | `928,316 B` |
| Activations | `204,800 B` |
| 分数阈值 | `0.10` |
| NMS IoU | `0.45` |

## 文件校验

```text
STM32H743_YOLOX_Nano_INT8.hex
SHA256: 9F1362467F13E283883004588DB717724F0419ACD224C148D9F38F0959C011B6

STM32H743_YOLOX_Nano_INT8.axf
SHA256: D8125552F5E7FC413F40604BFAEC9BD68FB7D9394B6F0BBDEB1C7F7E42F1B33E
```

## 烧录说明

1. 使用 ST-Link 连接板子 SWD 接口；
2. 打开 STM32CubeProgrammer 或 Keil MDK；
3. 选择 `STM32H743_YOLOX_Nano_INT8.hex`；
4. 确认烧录起始地址为 `0x08000000`；
5. 烧录后复位，串口 115200 查看日志。

## 备注

- 摄像头初始化失败会打印 `MID:0`，并进入 LED 闪烁错误循环；
- AI 运行期间 LCD 会停顿约 1.9 秒，这是 H743 无 NPU 的正常现象；
- 检测为 COCO 预训练模型，主要用于验证端到端部署流程。
