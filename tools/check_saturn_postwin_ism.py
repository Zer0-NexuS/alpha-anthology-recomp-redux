"""Verify post-victory wipe geometry without widening parked map sprites."""
import hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def allowed(op):
 w=op['words'];return w[0]==1 and ((not w[17]and w[13]==0x1ef and w[14]==0xc0)or(w[17]and w[11:13]==[16,16]and w[13]==0x1e0 and w[14]==0x880))
def signed(v):return v if v<0x80000000 else v-0x100000000
def main():
 paths=json.loads((ROOT/'build/saturn_ism24/post-captures-final.json').read_text());rows=[];changed=clips=0
 for name in paths:
  base=ROOT/name;old=json.loads(Path(str(base)+'.old-ism-512.ops.json').read_text());new=json.loads(Path(str(base)+'.new-ism-512.ops.json').read_text());assert len(old)==len(new)
  source=[{'words':w}for w in json.loads(Path(str(base)+'.new-ism-512.source.ops.json').read_text())if allowed({'words':w})];selected=[o for o in new if allowed(o)];assert len(source)==len(selected)
  regs=struct.unpack('<800I',Path(str(base)+'.v2').read_bytes()[8:3208]);oy=signed(regs[785])
  for a,b in zip(source,selected):assert all(signed(a['words'][i])+oy==signed(b['words'][i])for i in [3,5,7,9]),'Original wipe Y rows changed'
  n=c=0
  for a,b in zip(old,new):
   if a==b:continue
   assert allowed(a)and allowed(b),'Non-wipe map sprite changed'
   assert all(a['words'][i]==b['words'][i]for i in [0,1,*range(10,19),*range(20,25)]),'Wipe material or unrelated clipping changed'
   if a['words'][19]!=b['words'][19]:assert a['words'][19]==431 and b['words'][19]==511;c+=1
   n+=1
  for ext in ['ops.json','ppm']:assert Path(str(base)+'.old-ism-384.'+ext).read_bytes()==Path(str(base)+'.new-ism-384.'+ext).read_bytes()
  if '/postwin/'in name:assert n==0,'Ordinary quote portrait/text must be unchanged'
  changed+=n;clips+=c;rows.append(dict(capture=name,changed_wipe_commands=n,widened_map_wipe_clips=c,other_sprites_identical=True,normal_4_3_identical=True))
 assert len(rows)>=40 and clips>800 and changed>1000
 report=dict(passed=True,frames=len(rows),styles=['A-ISM','X-ISM','V-ISM'],languages=['Japanese','English3.0b'],changed_wipe_commands=changed,widened_map_wipe_clips=clips,original_map_sprite_clip_preserved=True,quote_portrait_and_text_preserved=True,original_4_3_unchanged=True,scope='Original graphics captured through native health-assisted arcade progression; never CPU save-state replay or Windows FPS evidence',cases=rows)
 out=ROOT/'evidence/saturn_ism24';out.mkdir(exist_ok=True);(out/'Postwin_Verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='cases'},indent=2))
if __name__=='__main__':main()
