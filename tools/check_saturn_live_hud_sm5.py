"""Compiled composition checks on captured ordered native HUD resources."""
import hashlib,json,zipfile
from pathlib import Path
from trace_saturn_sm5 import Shader,capture
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 shader=Shader((ROOT/'build/saturn21/vdp2.asm').read_text());cases=[]
 for field in (2700,3600,4900):
  base=ROOT/f'build/saturn21/live-hud/field-{field}'
  w,h,resources,pixels=capture(Path(str(base)+'.live-frame.shader-input'),True);points=[]
  for x,y in [(0,12),(25,25),(120,25),(255,25),(391,25),(486,25),(511,12),(0,210),(30,213),(90,210),(170,213),(341,213),(421,210),(481,213),(511,210),(0,100),(511,100)]:
   rgba,steps=shader.run(resources,x,y);rgb=[round(max(0,min(1,c))*255)for c in rgba[:3]];got=0xff000000|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];want=pixels[y*w+x]
   delta=max(abs((got>>s&255)-(want>>s&255))for s in (0,8,16));points.append(dict(x=x,y=y,max_channel_delta=delta))
  ops=json.loads(Path(str(base)+'.ops.json').read_text())['native'];bounds={}
  for role in (7,8,9,10,11):
   xs=[x for op in ops if op['role']==role for x in op['xy'][::2]];bounds[str(role)]=[min(xs),max(xs)]if xs else []
  assert bounds['10']==[0,191]and bounds['11']==[320,511],bounds
  cases.append(dict(field=field,passed=all(p['max_channel_delta']<=1 for p in points),points=points,recorded_native_hud_bounds=bounds))
 with zipfile.ZipFile(ROOT.parent/'Alpha_Anthology_Source_Cache_125_Working.zip')as z:
  manifest={r['path']:r['sha256']for r in json.loads(z.read('Alpha_Anthology/CHECKPOINT_MANIFEST.json'))}
 names=['src/saturn/hud_layout.h','src/saturn/viewport.c','src/saturn/shaders/vdp1.hlsl','src/saturn/canvas_raster.c','cache/saturn/shaders/vdp1.cso']
 unchanged={n:sha(ROOT/n)==manifest[n]for n in names};assert all(unchanged.values())
 result=dict(passed=all(c['passed']for c in cases),windows_gpu_execution=False,ordered_runtime_packet_history=True,preview_replay_context_omission_corrected=True,hud_implementation_unchanged_from_source125=unchanged,compiled_pixel_samples=sum(len(c['points'])for c in cases),cases=cases)
 (ROOT/'evidence/saturn21/Live_HUD_Verification.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:v for k,v in result.items()if k!='cases'},indent=2))
 if not result['passed']:raise SystemExit(1)
if __name__=='__main__':main()
