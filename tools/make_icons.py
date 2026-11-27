#!/usr/bin/env python3
"""make_icons.py - VestaFiles' icons from Lucide (lucide.dev, ISC licence), as VestaHome's (its skin/make_icons.py).

Each icon (its key, kIcon in files.cpp) is a Lucide SVG (cached in tools/lucide/, the licence beside them) drawn white
with its own antialiasing into a 48 x 48 PNG with transparency, VestaFiles/Skin/<key>.png; VestaFiles tints it with
the colour it draws in.

Usage: python tools/make_icons.py
"""
import os
import re
import urllib.request

import pymupdf

HERE = os.path.dirname(os.path.abspath(__file__))
SVG = os.path.join(HERE, 'lucide')
SKIN = os.path.join(HERE, '..', 'VestaFiles', 'Skin')
VERSION = '1.61.0'   # (VestaHome's)
BASE = 'https://unpkg.com/lucide-static@%s/' % VERSION
SIZE = 48

ICONS = {   # key -> Lucide's name ("!name": filled)
    'copy': 'copy', 'move': 'folder-input', 'delete': 'trash-2', 'rename': 'pencil-line', 'newdir': 'folder-plus',
    'props': 'info', 'all': 'list-checks', 'view': 'sliders-horizontal', 'close': 'x',
    'folder': 'folder', 'file': 'file', 'music': 'file-music', 'image': 'file-image', 'video': 'file-video',
    'text': 'file-text', 'archive': 'file-archive', 'exe': 'app-window', 'up': 'corner-left-up',
    'sd': 'save', 'usb': 'usb', 'flash': 'hard-drive', 'tick': 'check', 'warn': 'triangle-alert',
    'search': 'search', 'star': 'star', 'backspace': 'delete',
}


def svg_of(name):
    path = os.path.join(SVG, name + '.svg')
    if not os.path.exists(path):
        os.makedirs(SVG, exist_ok=True)
        data = urllib.request.urlopen(BASE + 'icons/%s.svg' % name, timeout=30).read()
        open(path, 'wb').write(data)
    return open(path, encoding='utf-8').read()


def inner(svg):   # the drawing inside <svg>, the comment dropped
    body = svg[svg.index('>', svg.index('<svg')) + 1:svg.rindex('</svg>')]
    return re.sub(r'<!--.*?-->', '', body, flags=re.S)


def compose(spec):
    fill = spec.startswith('!')
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24" fill="%s" '
            'stroke="#ffffff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><g>%s</g></svg>'
            % ('#ffffff' if fill else 'none', inner(svg_of(spec.lstrip('!')))))


def main():
    os.makedirs(SKIN, exist_ok=True)
    lic = os.path.join(SVG, 'LICENSE')
    if not os.path.exists(lic):
        os.makedirs(SVG, exist_ok=True)
        open(lic, 'wb').write(urllib.request.urlopen(BASE + 'LICENSE', timeout=30).read())
    made = 0
    for key, spec in ICONS.items():
        try:
            svg = compose(spec)
        except Exception as e:   # not in this version of the set
            print('MISSING %s (%s): %s' % (key, spec, e))
            continue
        doc = pymupdf.open(stream=svg.encode('utf-8'), filetype='svg')
        pix = doc[0].get_pixmap(matrix=pymupdf.Matrix(SIZE / 24.0, SIZE / 24.0), alpha=True)
        pix.save(os.path.join(SKIN, key + '.png'))
        made += 1
    print('%d icons -> %s' % (made, os.path.normpath(SKIN)))


if __name__ == '__main__':
    main()
