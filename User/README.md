# User

本目录是应用层代码。

## 文件说明

| 文件 | 说明 |
|---|---|
| `main.c` | 时钟、GPIO、ST7796 GPIO bit-bang 驱动、OV2640 显示、检测框和 5x7 标签绘制、主循环 |
| `ai_yolox.c` | X-CUBE-AI 初始化、CHW 输入预处理、YOLOX 三尺度解码、NMS、检测结果输出 |
| `ai_yolox.h` | AI 检测结构体和对外接口 |
| `stm32h7xx_hal_conf.h` | HAL 外设配置 |
| `stm32h7xx_it.c` / `.h` | 中断服务函数 |

## 主流程

```text
camera_capture()
  -> display_camera_frame()
  -> draw_ai_boxes()（使用上一次检测结果）
  -> 每 20 帧调用 ai_yolox_detect_frame()
```

## 注意

- AI 输入实际布局为 CHW，不是 HWC；
- 输入量化公式是 `q = RGB8 - 128`；
- LCD 面板 X 扫描方向是镜像的，标签文字需要按镜像方式绘制；
- AI 运行期间 LCD 会停顿约 1.9 秒，这是 H743 无 NPU 的正常现象。
