"""Check the HYPER MAX roster and its two selector arrows on native captures."""
import json
from pathlib import Path
from PIL import Image

folder = Path(__file__).resolve().parent


def objects(name):
    result = set()
    for line in (folder / f"{name}.log").read_text().splitlines():
        if line.startswith("OBJ "):
            _, x, y, tile, attr = line.split()
            result.add((int(x),int(y),int(tile,16),int(attr,16)))
    return result


def colors(name, region):
    image = Image.open(folder / f"{name}.wide.ppm").convert("RGB")
    return image.crop(region).getcolors(2048)


gray = {(x + dx, y + dy, 0x6B5CC + tile, 0x16)
        for x in (104,248) for y in (64,160)
        for dx,dy,tile in ((0,0,0),(16,0,1),(0,16,16),(16,16,17))}
assert not (gray & objects("grid-before"))
assert gray <= objects("grid-after")
original = Image.open(folder/"both-after.original.ppm").convert("RGB")
wide = Image.open(folder/"both-after.wide.ppm").convert("RGB")
for original_x, wide_x in ((16,16),(336,464)):
    for y in range(49,81):
        for dx in range(32):
            value = original.getpixel((original_x+dx,y))
            if min(value)>175:
                assert wide.getpixel((wide_x+dx,y))==value, (original_x,dx,y)


def portrait_ink(name, region):
    return sum(n for n, (r,g,b) in colors(name,region)
               if (r>g+25 and r>b+38) or (r>220 and g>145 and b<160))


for band in ((0,0,64,16),(0,208,64,224)):
    assert portrait_ink("alpha-before",band)>0
    assert portrait_ink("alpha-after",band)==0
assert portrait_ink("alpha-after",(448,0,512,16))>0
assert not (folder/"standalone/data/hyper").exists()
options = (folder/"app_options.log").read_text()
cold = (folder/"app_cold.log").read_text()
assert "own_save=true exited=true interpreted=0" in options
assert "own_settings_reloaded=true" in cold
assert "isolated save paths passed" in options
for side in ("01","10"):
    log = (folder/f"versus-com-{side}.log").read_text()
    assert "Interpreted 0\n" in log and "status 2 14 4 " in log
assert "Interpreted 0\n" in (folder/"training.log").read_text()
evidence = {
    "options_saved": True,
    "options_cold_reload": True,
    "gray_cells": 4,
    "mode_arrows": 2,
    "no_cross_side_banner": True,
    "standalone_com_both_sides": True,
    "standalone_training": True,
    "windows_desktop_verified": False,
}
(folder/"repair2_evidence.json").write_text(json.dumps(evidence,indent=2)+"\n")
print(json.dumps(evidence,indent=2))
