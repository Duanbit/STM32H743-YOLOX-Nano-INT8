# -*- coding: utf-8 -*-
import re
from pathlib import Path
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.enums import TA_JUSTIFY, TA_CENTER, TA_LEFT
from reportlab.lib import colors
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (SimpleDocTemplate, Paragraph, Spacer, Preformatted,
                                Table, TableStyle, PageBreak)
from reportlab.lib.units import mm

ROOT = Path(__file__).resolve().parents[1]
MD = ROOT / 'docs' / 'blog_stm32h743_yolox_nano.md'
PDF = ROOT / 'docs' / 'blog_stm32h743_yolox_nano.pdf'

pdfmetrics.registerFont(TTFont('CN', r'C:\Windows\Fonts\simhei.ttf'))
pdfmetrics.registerFont(TTFont('Code', r'C:\Windows\Fonts\consola.ttf'))

styles = {
    'title': ParagraphStyle('title', fontName='CN', fontSize=22, leading=32,
                            alignment=TA_CENTER, spaceAfter=12,
                            textColor=colors.HexColor('#17365D')),
    'subtitle': ParagraphStyle('subtitle', fontName='CN', fontSize=11, leading=18,
                               alignment=TA_CENTER, textColor=colors.HexColor('#444444')),
    'h1': ParagraphStyle('h1', fontName='CN', fontSize=16, leading=24,
                         spaceBefore=16, spaceAfter=8,
                         textColor=colors.HexColor('#17365D')),
    'h2': ParagraphStyle('h2', fontName='CN', fontSize=13, leading=21,
                         spaceBefore=12, spaceAfter=6,
                         textColor=colors.HexColor('#1F4E79')),
    'h3': ParagraphStyle('h3', fontName='CN', fontSize=11.5, leading=18,
                         spaceBefore=9, spaceAfter=4,
                         textColor=colors.HexColor('#2E75B6')),
    'body': ParagraphStyle('body', fontName='CN', fontSize=10, leading=17,
                           alignment=TA_LEFT, spaceAfter=6),
    'bullet': ParagraphStyle('bullet', fontName='CN', fontSize=10, leading=17,
                             leftIndent=16, firstLineIndent=-10, spaceAfter=4),
    'code': ParagraphStyle('code', fontName='Code', fontSize=7.4, leading=10,
                           backColor=colors.HexColor('#F3F3F3'),
                           borderColor=colors.HexColor('#D0D0D0'),
                           borderWidth=0.5, borderPadding=5,
                           leftIndent=4, rightIndent=4, spaceBefore=4, spaceAfter=8),
    'table': ParagraphStyle('table', fontName='CN', fontSize=7.8, leading=10.5),
}

def inline_md(text):
    text = text.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')
    # convert **bold** and `code` to simple reportlab tags
    text = re.sub(r'\*\*(.+?)\*\*', r'<b>\1</b>', text)
    text = re.sub(r'`(.+?)`', r'<font name="Code">\1</font>', text)
    return text

def make_table(rows):
    data = []
    for i, row in enumerate(rows):
        cells = [c.strip() for c in row.strip().strip('|').split('|')]
        if all(re.fullmatch(r':?-{2,}:?', c.replace(' ', '')) for c in cells):
            continue
        data.append([Paragraph(inline_md(c), styles['table']) for c in cells])
    if not data:
        return None
    t = Table(data, repeatRows=1, hAlign='LEFT')
    t.setStyle(TableStyle([
        ('GRID', (0,0), (-1,-1), 0.4, colors.HexColor('#B0B0B0')),
        ('BACKGROUND', (0,0), (-1,0), colors.HexColor('#DDEBF7')),
        ('VALIGN', (0,0), (-1,-1), 'TOP'),
        ('LEFTPADDING', (0,0), (-1,-1), 4),
        ('RIGHTPADDING', (0,0), (-1,-1), 4),
        ('TOPPADDING', (0,0), (-1,-1), 3),
        ('BOTTOMPADDING', (0,0), (-1,-1), 3),
    ]))
    return t

lines = MD.read_text(encoding='utf-8-sig').splitlines()
story = []

# Cover
story.append(Spacer(1, 36*mm))
story.append(Paragraph('从 0 到 1：在 STM32H743 上部署<br/>YOLOX-Nano INT8 摄像头目标检测', styles['title']))
story.append(Spacer(1, 7*mm))
story.append(Paragraph('嵌入式 AI 项目复盘与学习笔记', styles['subtitle']))
story.append(Paragraph('STM32H743VIT6 + OV2640 + ST7796 LCD + YOLOX-Nano INT8', styles['subtitle']))
story.append(Spacer(1, 5*mm))
story.append(Paragraph('https://github.com/Duanbit/STM32H743-YOLOX-Nano-INT8', styles['subtitle']))
story.append(Spacer(1, 18*mm))
story.append(Paragraph('关键词：STM32H743 / YOLOX-Nano / INT8 / X-CUBE-AI / ONNX Runtime / QDQ / DCMI / ST7796 / 嵌入式 AI', styles['subtitle']))
story.append(PageBreak())

story.append(Paragraph('目录', styles['h1']))
_toc = [
 '1. 项目目标与背景',
 '2. 硬件平台与接线',
 '3. 系统架构',
 '4. 摄像头采集：DCMI + DMA 双缓冲',
 '5. LCD 显示：GPIO bit-bang 驱动 ST7796',
 '6. YOLOX-Nano 原理',
 '7. 从 PyTorch 到 ONNX',
 '8. INT8 量化与校准',
 '9. X-CUBE-AI 8.1 部署',
 '10. 固件中的 AI 实现',
 '11. LCD 检测框与标签',
 '12. 性能分析与瓶颈',
 '13. 工程复现指南',
 '14. 这个项目最大的收获',
 '15. 后续可以怎么继续',
 '16. 总结',
 '附录：关键参数速查',
 '附录 B：关键代码拆解',
 '附录 C：调试时间线',
 '附录 D：学习路线与下一步清单',
]
for _item in _toc:
    story.append(Paragraph(_item, styles['body']))
story.append(PageBreak())


i = 0
n = len(lines)
while i < n:
    line = lines[i]
    stripped = line.strip()

    if not stripped:
        i += 1
        continue

    if stripped.startswith('```'):
        i += 1
        code = []
        while i < n and not lines[i].strip().startswith('```'):
            code.append(lines[i])
            i += 1
        i += 1
        txt = '\n'.join(code)
        story.append(Preformatted(txt, styles['code']))
        continue

    if stripped.startswith('|') and i + 1 < n and lines[i+1].strip().startswith('|'):
        rows = []
        while i < n and lines[i].strip().startswith('|'):
            rows.append(lines[i].strip())
            i += 1
        t = make_table(rows)
        if t is not None:
            story.append(t)
            story.append(Spacer(1, 4))
        continue

    if stripped.startswith('# '):
        story.append(Paragraph(inline_md(stripped[2:]), styles['h1']))
        i += 1
        continue
    if stripped.startswith('## '):
        story.append(Paragraph(inline_md(stripped[3:]), styles['h2']))
        i += 1
        continue
    if stripped.startswith('### '):
        story.append(Paragraph(inline_md(stripped[4:]), styles['h3']))
        i += 1
        continue
    if stripped in ('---', '***'):
        story.append(Spacer(1, 4*mm))
        i += 1
        continue
    if stripped.startswith('- '):
        story.append(Paragraph('- ' + inline_md(stripped[2:]), styles['bullet']))
        i += 1
        continue
    if re.match(r'^[0-9]+\.[ ]', stripped):
        story.append(Paragraph(inline_md(stripped), styles['bullet']))
        i += 1
        continue
    if stripped.startswith('> '):
        story.append(Paragraph(inline_md(stripped[2:]), styles['body']))
        i += 1
        continue

    # merge consecutive normal text lines into one paragraph
    block = [stripped]
    i += 1
    while i < n:
        s = lines[i].strip()
        if (not s or s.startswith('#') or s.startswith('```') or
            s.startswith('|') or s.startswith('- ') or re.match(r'^[0-9]+\.[ ]', s) or s.startswith('> ') or
            s in ('---', '***')):
            break
        block.append(s)
        i += 1
    story.append(Paragraph(inline_md(' '.join(block)), styles['body']))

def footer(canvas, doc):
    canvas.saveState()
    canvas.setFont('CN', 8)
    canvas.setFillColor(colors.HexColor('#666666'))
    canvas.drawString(18*mm, 10*mm, 'STM32H743 YOLOX-Nano INT8 项目复盘')
    canvas.drawRightString(A4[0]-18*mm, 10*mm, '第 %d 页' % doc.page)
    canvas.restoreState()

doc = SimpleDocTemplate(str(PDF), pagesize=A4,
                        leftMargin=18*mm, rightMargin=18*mm,
                        topMargin=16*mm, bottomMargin=16*mm,
                        title='STM32H743 YOLOX-Nano INT8 项目复盘',
                        author='Duanbit')
doc.build(story, onFirstPage=footer, onLaterPages=footer)
print('PDF written:', PDF)
print('size:', PDF.stat().st_size)
