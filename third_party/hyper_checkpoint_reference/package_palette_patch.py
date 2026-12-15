#!/usr/bin/env python3
"""Make the Bison select-palette update for an existing Hyper Alpha install."""
from pathlib import Path
import hashlib
import zipfile

root = Path(__file__).resolve().parent
output = root / 'deliverables/Hyper_Alpha_Bison_Palette_Fix_05.zip'
items = {
    'fbneo-hyper-alpha.exe': root / 'fbneo/fbneo.exe',
    'README.md': root / 'README_WINDOWS.md',
    'BOSS_SELECTION_FIX.md': root / 'BOSS_SELECTION_FIX.md',
    'verification/palette_fix_verification.json': root / 'build/palette_fix_verification.json',
    'verification/palette_p1_fixed.png': root.parent / 'build/palette_v5_p1.png',
    'verification/palette_p2_fixed.png': root.parent / 'build/palette_v5_p2.png',
}
assert all(path.is_file() and path.stat().st_size for path in items.values())
with zipfile.ZipFile(output, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for name, path in items.items():
        z.write(path, name)
with zipfile.ZipFile(output) as z:
    assert z.testzip() is None
print(output, output.stat().st_size, hashlib.sha256(output.read_bytes()).hexdigest())
