# Model

本目录保存 YOLOX-Nano 模型相关的 CubeMX 配置和 X-CUBE-AI 分析报告。

## 文件

| 路径 | 说明 |
|---|---|
| `YOLOX_AI.ioc` | STM32CubeMX 工程配置文件 |
| `.ai/` | X-CUBE-AI 生成的分析报告和计算图 JSON |

`.ai/` 中的文件是工具自动生成的，不建议手动修改。

## 模型参数

| 项目 | 数值 |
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

## 重新生成模型

完整流程见根目录 `README.md` 的"重新生成模型（可选）"章节：

- YOLOX-Nano 导出 ONNX opset 13；
- 用 6x6 stride-2 Conv 替换 Focus；
- 用 ONNX Runtime 1.15.1 做 QDQ 量化；
- 用 X-CUBE-AI 8.1.0 生成 C 代码；
- 复制生成文件到 `Middlewares/ST/AI/App/`。

如果输出量化参数变化，需要同步修改 `User/ai_yolox.c` 中的 `OUT_SCALE` 和 `OUT_ZP`。
