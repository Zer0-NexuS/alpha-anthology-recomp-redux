#!/usr/bin/env python3
"""Check colour independence and limit changed pixels to story-container wings."""
import argparse,hashlib,json,subprocess
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('captures',type=Path,nargs='+');a=p.parse_args();work=ROOT/'build/saturn_native_scene';work.mkdir(exist_ok=True)
 inc=[Path('/tmp/alpha-saturn-reference/include'),ROOT/'src/saturn',ROOT/'third_party/SaturnRecomp/runner/include',ROOT/'third_party/SaturnRecomp/recompiler/include']
 exe=work/'story-layout';subprocess.run(['c++','-std=c++20','-O2',*['-I'+str(p) for p in inc],str(ROOT/'tests/saturn_story_layout.cpp'),'-o',str(exe)],check=True)
 cases=[];colour_cases=0
 for capture in a.captures:
  r=subprocess.run([str(exe),str(capture)+'.render'],text=True,capture_output=True);print(r.stdout+r.stderr)
  if r.returncode:raise SystemExit(r.returncode)
  report=json.loads(r.stdout);colour_cases+=report['colour_word_side_cases']
  for width in [512,384]:
   before=Image.open(str(capture)+f'.before-{width}.ppm').convert('RGB');after=Image.open(str(capture)+f'.story-{width}.ppm').convert('RGB');assert before.size==after.size==(width,224);changed=0
   for y in range(224):
    for x in range(width):
     if before.getpixel((x,y))==after.getpixel((x,y)):continue
     assert width==512 and (x<64 or x>=448) and (y<32 or y>=176),(width,x,y)
     changed+=1
   assert changed>0 if width==512 else changed==0
   cases.append(dict(capture=str(capture),width=width,changed_pixels=changed,central_artwork_text_unchanged=True))
 report['colour_word_side_cases']=colour_cases
 report.update(pixel_cases=cases,sources={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [ROOT/'src/saturn/story_layout.h',ROOT/'src/saturn/gpu_canvas.cpp',ROOT/'tests/saturn_story_layout.cpp']})
 (ROOT/'evidence/saturn_story_containers.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
