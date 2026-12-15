#!/usr/bin/env python3
"""Restore the approved Barlow Condensed menu atlases for every build."""

import hashlib
import json
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
APPROVED_FONTS = {
    'menu_font.font': '93a232dc23701e71deb636ecdb7574967561938373c79cfc13a7446012ef47d0',
    'menu_font_small.font': '2eaf19ccc54e00bd69dfbbb013c1810c6e0b3f85b66d87c57c43eee61d7b7444',
    'menu_fonts.inc': 'fe72076998efda3974ef9c69070ffff8dba6fbae6e3c608cf7cba830d320e1de',
}


def approved_fonts():
    directory = ROOT/'reference/frontend/hostkit-fonts'
    fonts = {name: (directory/name).read_bytes() for name in APPROVED_FONTS}
    for name, data in fonts.items():
        if hashlib.sha256(data).hexdigest() != APPROVED_FONTS[name]:
            raise ValueError(f'Approved Anthology font changed: {name}')
    return fonts


def main():
    output = ROOT/'third_party/RecompHostKit/assets'
    for name, data in approved_fonts().items():
        path = output/name
        if not path.is_file() or path.read_bytes() != data:
            path.write_bytes(data)
    (ROOT/'evidence/frontend_font.json').write_text(json.dumps({
        'font': 'Barlow Condensed', 'files': APPROVED_FONTS,
    }, indent=2)+'\n')


if __name__ == '__main__':
    main()
