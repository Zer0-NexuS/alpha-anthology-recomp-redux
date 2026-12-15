#!/usr/bin/env python3
"""Render the actual menu code for review; do not claim a Windows game launch."""
import json,os,subprocess
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
def main():
 subprocess.run(['python3',str(ROOT/'tools/prepare_frontend_menu.py')],check=True,capture_output=True)
 kit=ROOT/'third_party/RecompHostKit';sdk=ROOT/'cache/validation-sdk';work=ROOT/'build/anthology_menu';work.mkdir(exist_ok=True);exe=work/'menu-review';out=ROOT/'evidence/menu_review';out.mkdir(exist_ok=True)
 subprocess.run(['c++','-std=c++20','-O2','-I'+str(sdk/'include'),'-I'+str(kit/'include'),str(ROOT/'tests/anthology_menu.cpp'),str(kit/'src/menu.cpp'),str(kit/'src/overlay_sdl.cpp'),'-L'+str(sdk/'lib'),'-l:libSDL3.so.0','-Wl,-rpath,'+str(sdk/'lib'),'-o',str(exe)],check=True)
 r=subprocess.run([str(exe),str(ROOT/'cache/menu'),str(work)],text=True,capture_output=True,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIO_DRIVER':'dummy','SDL_RENDER_DRIVER':'software'});print(r.stdout+r.stderr)
 if r.returncode:raise SystemExit(r.returncode)
 for p in work.glob('Menu_*.bmp'):
  im=Image.open(p);assert im.size==(1920,1080);im.save(out/(p.stem+'.png'))
 (ROOT/'evidence/anthology_menu_review.json').write_text(json.dumps(json.loads(r.stdout),indent=2)+'\n')
if __name__=='__main__':main()
