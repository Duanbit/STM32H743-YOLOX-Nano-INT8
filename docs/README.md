# Docs

本目录保存项目博客、调试资料、媒体素材和文档生成脚本。

## 内容

| 路径 | 说明 |
|---|---|
| `blog_stm32h743_yolox_nano.md` | 完整中文项目博客（约 1.36 万字） |
| `blog_stm32h743_yolox_nano.pdf` | 博客 PDF 学习版，12 页 |
| `research/` | LCD、NT35310、OV2640 等调试笔记和资料 |
| `media/` | LCD 接触表等调试媒体 |
| `CLEANUP_NOTES.md` | 目录清理记录 |
| `make_pdf.py` | 将博客 Markdown 转换为 PDF 的脚本 |

## 重新生成 PDF

需要 Python 3，以及 `reportlab`、`markdown`、`pymupdf` 等依赖。脚本使用 Windows 字体：

```text
C:\Windows\Fonts\simhei.ttf
C:\Windows\Fonts\consola.ttf
```

运行：

```powershell
python docs/make_pdf.py
```

生成的 PDF 会覆盖 `docs/blog_stm32h743_yolox_nano.pdf`。

## 注意

`research/` 和 `media/` 里的内容是调试过程资料，不是固件运行必需文件。
