# Firmware Releases

本目录按版本保存固件说明、版本元数据和下载链接；HEX/AXF 二进制作为 GitHub Release 附件发布。每个版本使用独立文件夹，禁止覆盖旧版本。

## 版本目录规范

```text
Firmware/
├─ README.md
└─ v1.0.0-20261214/
   ├─ README.md
   ├─ STM32H743_YOLOX_Nano_INT8.hex
   └─ STM32H743_YOLOX_Nano_INT8.axf
```

版本命名建议：

```text
v<主版本>.<次版本>.<修订版本>-<编译日期>
```

## 当前版本

| 版本 | 编译日期 | 模型 | 固件 |
|---|---|---|---|
| v1.0.0-20261214 | 2026-12-14 | YOLOX-Nano INT8 160x160 | [GitHub Release](https://github.com/Duanbit/STM32H743-YOLOX-Nano-INT8/releases/tag/v1.0.0-20261214) |

## 烧录

- HEX 基地址：`0x08000000`
- 可用 ST-Link + STM32CubeProgrammer，或 Keil MDK 下载
- 串口：`115200 8N1`

> 烧录前请确认板子为 STM32H743VIT6，且摄像头和 LCD 排线连接正确。
