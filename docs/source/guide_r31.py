"""Rebuild both R31 references with Python 3.12, ReportLab 4 and DejaVu Sans."""
from pathlib import Path
import json
import os
from reportlab.lib.colors import HexColor
from reportlab.lib.pagesizes import A4
from reportlab.lib.utils import simpleSplit
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen import canvas

DOCS = Path(__file__).resolve().parents[1]
PAGES = json.loads((DOCS / 'source/r31-guide.json').read_text(encoding='utf-8'))
FONTS = Path(os.getenv('DEJAVU_DIR', '/usr/share/fonts/truetype/dejavu'))
for name, suffix in [('Book', ''), ('Bold', '-Bold')]:
    pdfmetrics.registerFont(TTFont(name, str(FONTS / ('DejaVuSans' + suffix + '.ttf'))))

w, h = A4
x = 36
width = w - 2*x
ink = '#15181b'
accent = '#be2925'
gray = '#49515a'
line = '#d7dce0'
c = canvas.Canvas(str(DOCS/'Morph-Quick-Reference.pdf'), pagesize=A4, invariant=1)
c.setTitle('Morph R31 | OP-XY quick reference')
c.setAuthor('Liminal Operator')
c.setSubject('Morph, Hocket, Print Player and Mic Triggers')
md = ['# Morph R31 · Quick reference', '',
      '[Printable PDF](Morph-Quick-Reference.pdf) · [SDK 2 setup](INSTALLATION.md) · [Overview](../README.md)', '',
      'K1–K4 are the knobs above the screen. M1–M4 are the page keys below it. '
      'T1–T8 are the instrument tracks. Start with Morph selected on AUX 4. '
      'The screen previews use the controller renderer. Fonts can differ on the instrument.', '']


def label(x0, y, value, size=10, font='Book', colour=ink, right=False):
    c.setFont(font, size)
    c.setFillColor(HexColor(colour))
    (c.drawRightString if right else c.drawString)(x0, h-y, value)


def block(x0, y, rows, size, leading, font='Book', colour=ink):
    for i, row in enumerate(rows):
        label(x0, y+i*leading, row, size, font, colour)


def rule(y):
    c.setStrokeColor(HexColor(line))
    c.setLineWidth(0.55)
    c.line(x, h-y, w-x, h-y)


def gallery(images):
    for i in range(0, len(images), 2):
        group = images[i:i+2]
        md.append(' '.join(f'<img src="r31/{key}.png" width="360" alt="{title}">' for key, title in group))
        md.append('')


def table(groups, size, leading, padding, draw=False):
    y = 266
    for heading, rows in groups:
        if draw:
            label(x, y, heading, 12, 'Bold')
        y += 6
        for key, value in rows:
            left = simpleSplit(key, 'Bold', size-0.4, 117)
            right = simpleSplit(value, 'Book', size, width-134)
            if draw:
                rule(y)
                block(x, y+padding+size, left, size-0.4, leading, 'Bold', accent)
                block(x+134, y+padding+size, right, size, leading)
            y += leading*max(len(left), len(right))+2*padding
        y += 20
    return y-20


for i, (title, intro, images, sections, tip) in enumerate(PAGES, start=1):
    c.bookmarkPage('page'+str(i))
    c.addOutlineEntry(title, 'page'+str(i))
    label(x, 31, 'LIMINAL OPERATOR     /     OP-XY', 8.5, 'Bold', accent)
    label(w-x, 31, 'MORPH     /     R31     /     SDK 2', 8.5, 'Bold', gray, True)
    rule(41)
    label(x, 70, title, 23, 'Bold')
    assert pdfmetrics.stringWidth(intro, 'Book', 10.1) <= width
    label(x, 90, intro, 10.1, 'Book', gray)
    edge = (width-12)/2
    for j, (key, caption) in enumerate(images[:2]):
        pos = x+j*(edge+12)
        c.drawImage(str(DOCS/'r31'/(key+'.png')), pos, h-104-edge*220/480, edge, edge*220/480)
        label(pos, 236, caption, 8.4, 'Bold', gray)
    for sz in [10.5, 10.25, 10, 9.75, 9.5, 9.25, 9]:
        if table(sections, sz, sz*1.3, 4) <= 730:
            break
    assert table(sections, sz, sz*1.3, 4, True) <= 730, title
    lines = simpleSplit(tip, 'Book', 10, width-30)
    assert len(lines) <= 3
    c.setFillColor(HexColor('#f2f4f5'))
    c.rect(x, h-793, width, 54, fill=1, stroke=0)
    c.setFillColor(HexColor(accent))
    c.rect(x, h-793, 3, 54, fill=1, stroke=0)
    block(x+13, 770-6.5*(len(lines)-1), lines, 10, 13)
    label(x, 817, 'K = knob     /     M = page key     /     T = instrument track', 8.3, 'Book', gray)
    label(w-x, 817, f'{i:02}    /    {len(PAGES):02}', 8.5, 'Bold', gray, True)
    c.showPage()
    md.extend([f'## {i}. {title}', '', intro, ''])
    gallery(images[:2])
    for heading, rows in sections:
        md.extend(['### '+heading.replace('   ', ' · '), '', '| Control | Action |', '| --- | --- |'])
        md.extend(f'| **{key}** | {value} |' for key, value in rows)
        md.append('')
    md.extend(['> '+tip, ''])
    if images[2:]:
        md.extend(['<details>', '<summary>More screens</summary>', ''])
        gallery(images[2:])
        md.extend(['</details>', ''])
c.save()
(DOCS/'QUICK_REFERENCE.md').write_text('\n'.join(md), encoding='utf-8')
