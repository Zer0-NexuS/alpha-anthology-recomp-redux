"""Run the actual SM5 sprite program on captured wipe polygons at both edges."""
import hashlib,json
from pathlib import Path
from trace_saturn_sm5 import Shader
ROOT=Path(__file__).resolve().parents[1]
def main():
 assembly=ROOT/'build/saturn_ism24/vdp1.asm';shader=Shader(assembly.read_text());rows=[]
 cases=[('A','postwin-original',5616),('X','postwin-x-full',6492),('V','postwin-v',4212),('English A','postwin-english',5616)]
 for style,directory,field in cases:
  base=ROOT/f'build/saturn_ism24/{directory}/field-{field}';samples=[]
  for x in [432,480,500,511]:
   old_new=[]
   for tag in ['old-ism','new-ism']:
    ops=json.loads(Path(str(base)+f'.{tag}-512.ops.json').read_text());flat=[o['words']for o in ops if o['colr']==0x1ef and not o['words'][17]];assert flat
    params=[0]*800;params[269]=params[270]=1
    resources=[[0]*131072,params,[n for op in flat for n in op],[n for _ in range(512)for n in [0,len(flat)]],list(range(len(flat)))]
    result,_=shader.run(resources,x,4,uavs={0:[0]*262144,1:[0]*262144});old_new.append(result[flat[0][1]&1])
   assert old_new==[0,0x1ef],(style,x,old_new)
   samples.append(dict(x=x,y=4,before=old_new[0],after=old_new[1],expected_wipe_index=0x1ef))
  rows.append(dict(style=style,capture=str(base.relative_to(ROOT)),samples=samples))
 report=dict(passed=True,pixel_samples=sum(len(r['samples'])for r in rows),old_right_edge_gap_reproduced=True,new_wipes_reach_right_canvas_edge=True,bytecode_sha256=hashlib.sha256((ROOT/'cache/saturn/shaders/vdp1.cso').read_bytes()).hexdigest(),assembly_sha256=hashlib.sha256(assembly.read_bytes()).hexdigest(),windows_gpu_execution=False,scope='Actual compiled cs_5_0 sprite arithmetic with captured original wipe polygons and a controlled zero destination',cases=rows)
 (ROOT/'evidence/saturn_ism24/Compiled_Clip_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='cases'},indent=2))
if __name__=='__main__':main()
