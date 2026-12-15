"""Check compiled SM5 at actual stage margins; never a hardware FPS claim."""
import argparse,concurrent.futures,hashlib,json
from pathlib import Path
from trace_saturn_sm5 import Shader,capture
ROOT=Path(__file__).resolve().parents[1]
def check(path):
 shader=Shader((ROOT/'build/saturn21/vdp2.asm').read_text())
 w,h,resources,pixels=capture(path,True);points=[]
 for x,y in [(0,20),(8,80),(w//2,120),(w-9,80),(w-1,180)]:
  rgba,steps=shader.run(resources,x,y);rgb=[round(max(0,min(1,c))*255)for c in rgba[:3]]
  got=0xff000000|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];want=pixels[y*w+x]
  delta=max(abs((got>>s&255)-(want>>s&255))for s in (0,8,16))
  points.append(dict(x=x,y=y,max_channel_delta=delta,steps=steps))
 return dict(path=str(path.relative_to(ROOT)),points=points,passed=all(r['max_channel_delta']<=1 for r in points))
def main():
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--suffix',default='.finalbg');args=parser.parse_args()
 cases=json.loads((ROOT/'reference/saturn_background_layer_measurements.json').read_text())['cases']
 paths=[ROOT/'build/saturn_stage_matrix'/c['name'].lower()/f'field-{field}{args.suffix}-512.shader-input'for c in cases for field in (2700,3600,4900)]
 with concurrent.futures.ProcessPoolExecutor(max_workers=2)as pool:rows=list(pool.map(check,paths))
 report=dict(passed=all(r['passed']for r in rows),stage_routes=len(cases),captures=len(rows),pixel_samples=sum(len(r['points'])for r in rows),windows_gpu_execution=False,source_hlsl_sha256=hashlib.sha256((ROOT/'src/saturn/shaders/vdp2.hlsl').read_bytes()).hexdigest(),bytecode_sha256=hashlib.sha256((ROOT/'cache/saturn/shaders/vdp2.cso').read_bytes()).hexdigest(),scope='Private compiled cs_5_0 arithmetic versus literal shader replay of retained original graphics inputs; cloned command replays are background-only and omit live HUD semantic context',cases=rows)
 (ROOT/'evidence/saturn21/Compiled_Shader_Check.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='cases'},indent=2))
 if not report['passed']:raise SystemExit(1)
if __name__=='__main__':main()
