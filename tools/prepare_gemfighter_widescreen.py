"""Adjust the operands of Gem Fighter's verified PS2 camera and wall routines."""

import hashlib
import json
import os
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
MARGIN = 'alpha::gemfighter::BattleMargin(c)'
VIDEO_READ = 'const uint32_t value = R16(c, ea1);'

# CPS2Recomp Pocket Fighter's NearPicture, CameraAcross, KeepIn and KeepBothIn
# correspond to these relocated PS2 instructions. Preserve each native operation
# and its side effects, with just the widescreen operand changed.
INSTRUCTIONS = {
    'native_003.cpp': (
        (0x004DC2, '0640 0040', '0x40u', f'0x40u + {MARGIN}'),
        (0x004DC6, '0C40 0200', '0x200u', f'0x200u + 2 * {MARGIN}'),
        (0x0068F2, '302E 0046', VIDEO_READ, f'const uint32_t value = uint16_t(R16(c, ea1) - {MARGIN});'),
        (0x00691E, '302E 0044', VIDEO_READ, f'const uint32_t value = uint16_t(R16(c, ea1) + {MARGIN});'),
    ),
    'native_008.cpp': (
        (0x013606, '906B 0012', VIDEO_READ, f'const uint32_t value = uint16_t(R16(c, ea1) - {MARGIN});'),
        (0x01361E, '0440 0180', '0x180u', f'0x180u + 2 * {MARGIN}'),
    ),
    'native_025.cpp': (
        (0x013694, '906B 0012', VIDEO_READ, f'const uint32_t value = uint16_t(R16(c, ea1) - {MARGIN});'),
        (0x0136B8, '0440 0180', '0x180u', f'0x180u + 2 * {MARGIN}'),
    ),
}


def prepare(sources, directory):
    pins = json.loads((ROOT / 'reference/gemfighter_native_aot184.json').read_text())['outputs']
    directory.mkdir(parents=True, exist_ok=True)
    found = set()
    result = []
    for source in sources:
        if source.name not in INSTRUCTIONS:
            result.append(source)
            continue
        original = source.read_text()
        unlinked = re.sub(r'\bgemfighter_(fn_[0-9A-F]+)\b', r'\1', original)
        pin = pins['cache/aot/gemfighter/' + source.name]
        if hashlib.sha256(unlinked.encode()).hexdigest() != pin:
            raise ValueError('Unexpected Gem Fighter native code in ' + str(source))
        text = original
        for address, opcode, before, after in INSTRUCTIONS[source.name]:
            pattern = rf'(?m)^    // {address:06X}: [^\n]*\b{opcode}\n    {{\n.*?^    }}\n'
            match = re.search(pattern, text, re.DOTALL)
            if not match or match[0].count(before) != 1:
                raise ValueError(f'Unexpected Gem Fighter wide operand at {address:06X}')
            text = text[:match.start()] + match[0].replace(before, after, 1) + text[match.end():]
        declaration = Path(os.path.relpath(source.parent / 'native_decl.h', directory)).as_posix()
        rules = Path(os.path.relpath(ROOT / 'src/gemfighter_widescreen.h', directory)).as_posix()
        text = text.replace('#include "native_decl.h"', f'#include "{declaration}"\n#include "{rules}"', 1)
        target = directory / source.name
        if not target.is_file() or target.read_text() != text:
            target.write_text(text)
        result.append(target)
        found.add(source.name)
    if found != INSTRUCTIONS.keys():
        raise ValueError('Incomplete Gem Fighter native widescreen inputs')
    return result
