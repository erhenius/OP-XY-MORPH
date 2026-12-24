"""Generate the R31 Markdown and PDF from one control reference.

Requires Python 3.12, ReportLab 4 and regular/bold DejaVu Sans in DEJAVU_DIR.
The screenshots are committed renderer previews. No SDK or device is needed.
"""
import json
import os
import re
from pathlib import Path

from reportlab.lib.colors import HexColor
from reportlab.lib.utils import simpleSplit
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen import canvas

DOCS = Path(__file__).resolve().parents[1]
GUIDE = json.loads((DOCS / 'source/r31-guide.json').read_text(encoding='utf-8'))
FONTS = Path(os.getenv('DEJAVU_DIR', '/usr/share/fonts/truetype/dejavu'))
BASE = 'https://github.com/erhenius/OP-XY-MORPH'
WEB = BASE + '/blob/main/docs/QUICK_REFERENCE.md'
SECTIONS = ['Morph', 'HUD', 'Hocket', 'Print Player', 'Mic Triggers']
ENTRY = ['AUX 4', 'Tap the active track', 'Instrument HUD M4', 'Hold Tempo for 1 s', 'Shift + Tempo']
START = [3 + sum(len(c['pages']) for c in GUIDE[:i]) for i in range(len(GUIDE))]
COUNT = 2 + sum(len(c['pages']) for c in GUIDE)
W, H = 1040, 680
WHITE, BLACK, DIM = '#F5F4F0', '#111213', '#B4B9BD'
RED, RULE, BODY = '#FF545C', '#414447', '#DFE1E2'
COVER = 'Morph is one SDK 2 controller on AUX 4. Hocket, Print Player and Mic Triggers are built into it.'
KEYS = 'K1–K4 are the knobs above the screen. M1–M4 are the page keys below it. T1–T8 select instrument tracks.'
PREVIEWS = 'Screens come from the R31 renderer. Example values and fonts may differ on the instrument.'


def slug(name):
    return re.sub('[^a-z0-9 -]', '', name.lower()).replace(' ', '-')


def key_prefix(page):
    return {'Push': 'K', 'Turn': 'K', 'Shift + turn': 'K', 'Page': 'M'}.get(page['gesture'], '')


def write_markdown():
    md = ['# Morph R31 · Illustrated quick reference', '',
          '[Download the PDF](Morph-Quick-Reference.pdf) · [SDK 2 setup](INSTALLATION.md) · [Morph](../README.md)', '',
          '**' + COVER + '** Build the [integrated source](../sdk2/morphcapture) once. Leave the standalone packages out of this build.', '',
          '## Contents', '', KEYS + ' A plus sign means hold the controls together. ' + PREVIEWS, '',
          '| Tool | Open it | PDF |', '| --- | --- | --- |']
    for i, group in enumerate(GUIDE):
        last = START[i] + len(group['pages']) - 1
        md.append(f"| [{SECTIONS[i]}](#{slug(group['title'])}) | {ENTRY[i]} | {START[i]}–{last} |")
    md += ['', '## One performance across all four tools', '',
           'Choose a sustained patch on T1. Start Hum with Hold and leave the mic route on Follow. '
           'Select Hocket Arp on T1 and choose Repeat. Sing two different pitches, then clap to release. '
           'Use Morph to sweep the sound. To keep the notes, play a complete pass with the sequencer running and use Print Player. '
           'Record the K4 movement separately on AUX M1.', '']
    for i, group in enumerate(GUIDE):
        md += ['## ' + group['title'], '',
               ' · '.join(f"[{p['name']}](#{slug(p['name'])})" for p in group['pages']), '']
        seen = {}
        for page in group['pages']:
            md += ['### ' + page['name'], '', page['intro'], '']
            image = page['image']
            if image not in seen:
                md += [f'<img src="r31/{image}.png" width="480" alt="{page["where"]} · {page["name"]}">', '']
                seen[image] = slug(page['name'])
            else:
                md += [f"[See the {page['where']} screen](#{seen[image]})", '']
            prefix = key_prefix(page)
            labels = [f'{prefix}{j+1} · {s}' if prefix else s for j, s in enumerate(page['keys'])]
            md += ['**' + page['gesture'] + '**　' + '　 / 　'.join(labels), '']
            for title, body in page['steps']:
                md += [f'- **{title}** — {body}']
            title, body = page['tip']
            md += ['', f'> **{title}** · {body}', '', f"[Back to {SECTIONS[i]}](#{slug(group['title'])}) · [Top](#contents)", '']
    md += ['[Source and preview credits](PROVENANCE.md) · [Test record](VALIDATION.md) · [Earlier SDK 1.46 guide](legacy/Morph-Quick-Reference.pdf)', '']
    (DOCS / 'QUICK_REFERENCE.md').write_text('\n'.join(md), encoding='utf-8')


class Book:
    def __init__(self):
        for font, suffix in [('Book', ''), ('Bold', '-Bold')]:
            pdfmetrics.registerFont(TTFont(font, str(FONTS / ('DejaVuSans' + suffix + '.ttf'))))
        self.c = canvas.Canvas(str(DOCS / 'Morph-Quick-Reference.pdf'), pagesize=(W, H), invariant=1)
        self.c.setTitle('Morph R31 · Illustrated quick reference')
        self.c.setSubject('OP-XY · Morph, Hocket, Print Player and Mic Triggers')
        self.c.setAuthor('Liminal Operator')

    def box(self, x, y, w, h, color):
        self.c.setFillColor(HexColor(color))
        self.c.rect(x, H-y-h, w, h, stroke=0, fill=1)

    def label(self, x, y, s, size=14, font='Book', color=WHITE, width=None, align=0):
        length = pdfmetrics.stringWidth(s, font, size)
        if width and length > width + .05:
            raise ValueError(f'Page {self.c.getPageNumber()} text too wide ({length:.1f} > {width}) {s}')
        self.c.setFont(font, size)
        self.c.setFillColor(HexColor(color))
        self.c.drawString(x - length * align, H-y, s)

    def paragraph(self, x, y, s, w, size=15, leading=20, color=BODY):
        lines = simpleSplit(s, 'Book', size, w)
        for ln in lines:
            self.label(x, y, ln, size, color=color, width=w)
            y += leading
        return y

    def link(self, target, x, y, w, h):
        bounds = (x, H-y-h, x+w, H-y)
        if target.startswith('https://'):
            self.c.linkURL(target, bounds, relative=0, thickness=0)
        else:
            self.c.linkRect('', target, bounds, relative=0, thickness=0)

    def begin(self, name, key, level):
        self.c.bookmarkPage(key)
        self.c.addOutlineEntry(name, key, level, closed=level == 0)
        self.box(0, 0, W, H, BLACK)
        self.box(40, 30, 11, 11, RED)
        self.label(62, 41, 'LIMINAL OPERATOR     /     OP-XY', 13, 'Bold')
        self.label(1000, 41, 'MORPH     /     SDK 2     /     R31', 13, 'Bold', DIM, align=1)
        self.box(40, 58, 960, 1, RULE)

    def finish(self, section=-1):
        self.box(40, 620, 960, 1, RULE)
        x = 40
        for i, label in enumerate(['Contents'] + SECTIONS):
            color = RED if i == section + 1 else DIM
            self.label(x, 652, label, 14, 'Bold', color)
            width = pdfmetrics.stringWidth(label, 'Bold', 14)
            self.link('contents' if not i else f's{i-1}', x-4, 633, width+10, 28)
            x += width + 30
        self.label(1000, 652, f'{self.c.getPageNumber():02d}   /   {COUNT}', 14, 'Bold', align=1)
        self.c.showPage()

    def cover(self):
        self.begin('Morph R31', 'cover', 0)
        self.label(36, 166, 'Morph', 98, 'Bold', width=480)
        self.label(44, 211, 'Illustrated quick reference', 27, 'Book', DIM)
        self.c.drawImage(str(DOCS / 'images/morph-logo.png'), 641, H-278, 356, 218, preserveAspectRatio=True)
        self.paragraph(44, 255, COVER, 542, 19, 26)
        for j, (name, entry, page) in enumerate(zip(SECTIONS, ENTRY, START)):
            y = 345+j*48
            self.box(42, y-28, 954, 1, RULE)
            self.label(44, y+1, name, 20, 'Bold')
            self.label(352, y, entry, 19, 'Book', BODY)
            self.label(992, y, f'{page:02d}   →', 18, 'Bold', RED, align=1)
            self.link(f's{j}', 40, y-25, 960, 44)
        self.label(44, 593, 'Build Morph once. All four tools share one controller. Select any chapter to begin.', 15, 'Book', DIM)
        self.finish()

    def contents(self):
        self.begin('Contents', 'contents', 0)
        self.label(39, 110, 'Find a control', 38, 'Bold')
        self.label(41, 143, KEYS, 15, color=BODY, width=960)
        for i, group in enumerate(GUIDE):
            x = [40, 40, 370, 700, 370][i]
            y = [187, 403, 187, 187, 411][i]
            self.label(x, y, SECTIONS[i].upper(), 14, 'Bold', RED)
            self.link(f's{i}', x, y-16, 260, 20)
            for k, page in enumerate(group['pages']):
                yy = y + 25 + k*20
                self.label(x, yy, f'{START[i]+k:02d}', 13, 'Bold', DIM)
                self.label(x+31, yy, page['name'], 13.3, width=274)
                self.link(f'p{START[i]+k}', x, yy-16, 304, 21)
        self.label(700, 429, 'ON THE WEB', 14, 'Bold', RED)
        for k, (label, url) in enumerate([('Source and SDK 2 setup', BASE+'/blob/main/docs/INSTALLATION.md'),
                                           ('Web guide and animations', BASE), ('Test results', BASE+'/blob/main/docs/VALIDATION.md')]):
            self.label(700, 458+25*k, label+'  ↗', 14)
            self.link(url, 700, 440+25*k, 280, 23)
        self.paragraph(700, 553, PREVIEWS, 291, 13, 18, DIM)
        self.finish()

    def strip(self, page):
        self.label(40, 446, page['gesture'].upper(), 13, 'Bold', DIM)
        prefix = key_prefix(page)
        for k, val in enumerate(page['keys']):
            x = 96 + k*122
            if prefix == 'K':
                self.c.setFillColor(HexColor(['#65696D', '#93979A', '#C2C5C6', '#F3F3EF'][k]))
                self.c.circle(x, H-485, 21, fill=1, stroke=0)
            elif prefix == 'M':
                self.c.setFillColor(HexColor('#33373B'))
                self.c.roundRect(x-32, H-505, 64, 40, 9, stroke=0, fill=1)
            else:
                self.box(x-48, 469, 96, 1, RULE)
            if prefix:
                self.label(x, 490, prefix+str(k+1), 14, 'Bold', BLACK if k and prefix=='K' else WHITE, align=.5)
            self.label(x, 533 if prefix else 502, val, 13.25, 'Bold', width=117, align=.5)
        self.label(40, 587, page['where'], 12.5, 'Bold', DIM, width=480)

    def page(self, section, index, page):
        num = START[section]+index
        title = page['name']
        if not index:
            self.c.bookmarkPage(f's{section}')
            self.c.addOutlineEntry(SECTIONS[section], f's{section}', 0, closed=True)
        self.begin(title, f'p{num}', 1)
        self.label(40, 95, title, 32, 'Bold', width=958)
        self.label(41, 128, page['intro'], 17, color=BODY, width=958)
        self.c.drawImage(str(DOCS / 'r31' / (page['image']+'.png')), 40, H-394, 480, 220, preserveAspectRatio=True)
        self.strip(page)
        y = 182
        for j, (heading, text) in enumerate(page['steps']):
            self.label(553, y, f'0{j+1}', 14, 'Bold', RED)
            self.label(588, y, heading, 17, 'Bold', width=410)
            y = self.paragraph(588, y+23, text, 410, 14.4, 18.5) + 17
        title, text = page['tip']
        y = max(y, 524)
        self.box(553, y-12, 21, 3, RED)
        self.label(588, y, title.upper(), 13, 'Bold', RED, width=410)
        end = self.paragraph(588, y+21, text, 410, 14, 18)
        if end > 624:
            raise ValueError(f'Page {num} text ends at {end}')
        self.finish(section)


def main():
    book = Book()
    book.cover()
    book.contents()
    for i, group in enumerate(GUIDE):
        for k, page in enumerate(group['pages']):
            book.page(i, k, page)
    book.c.save()
    write_markdown()
    print(f'Generated {COUNT} pages for {len(GUIDE)} sections.')


if __name__ == '__main__':
    main()
