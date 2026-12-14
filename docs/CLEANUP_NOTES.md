# H743 Bringup 目录清理记录

清理日期：2026-12-14

保留：

- Camera_LCD_Display/        最终项目（GitHub 仓库）
- YOLOX_AI/                  CubeMX .ioc 和 X-CUBE-AI 分析报告
- Firmware/                  当前可烧录 HEX/AXF
- docs/research/             LCD/OV2640 调试笔记
- docs/media/                演示视频和 LCD 接触表

删除：

- 所有 LCD_*/Camera_*/AC5_Test 中间实验工程
- 各 Keil 工程的 Output/ 编译产物
- lcd_frames/、lcd_frames_2fps/
- 临时调试图片和 raw 数据

说明：删除的工程都可以通过最终 Camera_LCD_Display 工程重新构建。
