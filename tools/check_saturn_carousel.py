#!/usr/bin/env python3
"""Render the new menu slot and launch the actual native Saturn sidecar."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
def main():
    subprocess.run(['python3',str(ROOT/'tools/prepare_frontend_menu.py')],check=True,capture_output=True)
    kit=ROOT/'third_party/RecompHostKit';sdk=ROOT/'cache/validation-sdk';work=ROOT/'build/saturn_linux';exe=work/'carousel-check'
    subprocess.run(['c++','-std=c++20','-O2','-I'+str(sdk/'include'),'-I'+str(kit/'include'),str(ROOT/'tests/saturn_carousel.cpp'),
        str(kit/'src/menu.cpp'),str(kit/'src/overlay_sdl.cpp'),'-L'+str(sdk/'lib'),'-l:libSDL3.so.0','-Wl,-rpath,'+str(sdk/'lib'),'-o',str(exe)],check=True)
    env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIO_DRIVER':'dummy','SDL_RENDER_DRIVER':'software'}
    with tempfile.TemporaryDirectory(prefix='saturn-carousel-',dir=work) as directory:
        root=Path(directory);data=root/'saturn';data.mkdir();os.link(ROOT.parent/'upload/Street Fighter Zero 3 (Japan).chd',data/'game.chd');os.link(ROOT/'cache/saturn/bios.bin',data/'bios.bin')
        capture=root/'menu.bmp'
        run=subprocess.run([str(exe),str(ROOT/'cache/menu'),str(data),str(root/'preferences'),str(capture)],capture_output=True,text=True,env=env)
        (ROOT/'evidence/saturn_carousel.log').write_text(run.stdout+run.stderr)
        if run.returncode:raise SystemExit(run.stdout+run.stderr)
        report=json.loads(run.stdout.strip().splitlines()[-1]);image=Image.open(capture);assert image.size==(1920,1080)
        image.save(ROOT/'evidence/Saturn_Carousel_1080p.png')
    (ROOT/'evidence/saturn_carousel.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
