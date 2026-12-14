# Third-Party Notices

本项目包含或引用了以下第三方组件，使用时请遵守各自许可证。

## STMicroelectronics

- STM32H7 HAL 驱动
- X-CUBE-AI 8.1.0 生成模型代码
- NetworkRuntime810_CM7_Keil.lib

这些文件来自 STMicroelectronics 的 STM32Cube / X-CUBE-AI 软件包，版权归 STMicroelectronics 所有，使用受 ST 软件许可协议约束。

## YOLOX

- 项目：YOLOX
- 作者/维护方：Megvii
- 许可证：Apache License 2.0
- 本项目使用的 `yolox_nano.pth` 为 COCO 预训练权重，模型结构和训练代码来自 YOLOX 项目。

## ALIENTEK / 正点原子

板级驱动、启动文件、系统代码和硬件资料参考正点原子 STM32H743VIT6 小系统板资料。相关代码版权归原作者所有，使用受原始许可约束。

## Generated Model

`Middlewares/ST/AI/App/yolox_ort115*` 是由 YOLOX-Nano ONNX 模型经 ONNX Runtime QDQ 量化和 X-CUBE-AI 8.1.0 编译生成的 C 模型代码。