"""Compare actual ISM draw commands with their original authored rows."""
import hashlib,json,struct
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
def signed(v):return v if v<0x80000000 else v-0x100000000
def match(o):
 w=o['words'];return w[0]==1 and ((not w[17]and w[13]==0x1ef and w[14]==0xc0)or(w[17]and w[11:13]==[16,16]and w[13]==0x1e0 and w[14]==0x880))
def main():
 changed=logo_frames=0;rows=[]
 for render in sorted((ROOT/'build/saturn_ism_transitions').rglob('*.render')):
  base=render.with_suffix('');old=json.loads(Path(str(base)+'.size-before-512.ops.json').read_text());new=json.loads(Path(str(base)+'.size-after-512.ops.json').read_text());assert len(old)==len(new)
  raw=json.loads(Path(str(base)+'.size-after-512.source.ops.json').read_text());source=[{'words':o}for o in raw if match({'words':o})];native=[o for o in new if match(o)];assert len(source)==len(native)
  regs=struct.unpack('<800I',Path(str(base)+'.v2').read_bytes()[8:3208]);oy=signed(regs[785]);count=0
  for a,b in zip(source,native):
   assert all(signed(a['words'][i])+oy==signed(b['words'][i])for i in [3,5,7,9]),str(base)
  for a,b in zip(old,new):
   if a==b:continue
   assert match(a)and a['words'][:2]==b['words'][:2]and a['words'][10:]==b['words'][10:]
   assert a['xy'][::2]==b['xy'][::2],'Existing full-width horizontal fit changed'
   count+=1
  cells=[o for o in native if o['words'][17]]
  if cells and max(v for o in cells for v in o['xy'][1::2])-min(v for o in cells for v in o['xy'][1::2])+1<=128 and max(v for o in cells for v in o['xy'][::2])-min(v for o in cells for v in o['xy'][::2])+1>=384:
   assert [o for o in old if match(o)and o['words'][17]]==cells;logo_frames+=1
  for ext in ['ppm','ops.json']:assert Path(str(base)+'.size-before-384.'+ext).read_bytes()==Path(str(base)+'.size-after-384.'+ext).read_bytes()
  changed+=count;rows.append(dict(capture=str(base.relative_to(ROOT)),native_y_rows=True,changed_commands=count,all_other_commands_and_native_x_unchanged=True,original_4_3_identical=True))
 assert len(rows)==62 and changed>1200 and logo_frames>10
 report=dict(passed=True,frames=len(rows),styles=['A-ISM','X-ISM','V-ISM'],restored_native_height_commands=changed,logo_frames_preserved=logo_frames,horizontal_fit_unchanged=True,original_y_restored_from_source_commands=True,windows_gpu_execution=False,scope='Literal production geometry replay of original graphics; no Windows timing claim',cases=rows)
 out=ROOT/'evidence/saturn_ism24';out.mkdir(exist_ok=True);(out/'Prebattle_Size_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='cases'},indent=2))
if __name__=='__main__':main()
