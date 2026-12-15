"""Fit independent bands while preserving original rigid terrain registration."""
import hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def fingerprint(data):
 value=2166136261
 for byte in data:value=((value^byte)*16777619)&0xffffffff
 return value
def scroll_fixed(regs,layer):
 address=(0x70,0x80,0x90,0x94)[layer]
 value=(regs[address//2]&2047)<<8
 if layer<2:value|=(regs[(address+2)//2]>>8)&255
 return value
def registration_witnesses(rows):
 samples={}
 for row in rows:
  stage=row['observed_stage_module']
  for name,digest in row['captures'].items():
   path=ROOT/name;data=path.read_bytes()
   assert hashlib.sha256(data).hexdigest()==digest,name
   assert data[:8]==b'AV2SNAP1',name
   regs=struct.unpack_from('<800I',data,8)
   samples.setdefault(stage,[]).append(dict(source=name,sha256=digest,scroll_fixed=[scroll_fixed(regs,n)for n in range(4)]))
 witnesses={};period=2048*256
 for stage,values in samples.items():
  base=[v['scroll_fixed'][0]for v in values]
  moving=max(base)-min(base)>=64*256
  for layer in range(1,4):
   phases=sorted({(v['scroll_fixed'][layer]-v['scroll_fixed'][0])%period for v in values})
   witnesses[(stage,layer)]=dict(registered_with_terrain=moving and len(phases)==1,
     terrain_motion_witness=moving,relative_phases_fixed=phases,samples=values)
 return witnesses
def main():
 rows=json.loads((ROOT/'reference/saturn_background_layer_measurements.json').read_text())['cases']
 registration=registration_witnesses(rows)
 fingerprints=[fingerprint(p.read_bytes()[:64])for p in sorted((ROOT/'cache/saturn/zero3').glob('STG*.Z'))]
 assert len(fingerprints)==len(set(fingerprints)),'Resident stage identity collision'
 profiles={};proof=[]
 for row in rows:
  name=row['name'].lower();stage=row['observed_stage_module']
  code=ROOT/f'cache/saturn/zero3/STG{stage:02X}.Z'
  width=row['source_width']
  layer_rows=[]
  for measured in row['layers']:
   layer=measured['layer']
   domain=min(1024,measured['period'])
   runs=[(a,min(b+1,domain))for a,b in measured['occupied_runs']if a<domain]
   if not runs:continue
   art_left=min(a for a,b in runs);art_right=max(b for a,b in runs)
   scroll=measured['scroll_pixels'];lo,hi=min(scroll),max(scroll)
   # An alpha silhouette has intentional empty space. Preserve every column
   # shown by the original board as part of the valid authored interval.
   left=min(art_left,lo);right=max(art_right,hi+width)
   finite=art_right-art_left>=width and hi-lo<512
   periodic=measured['period']==512 and art_left==0 and art_right==512
   needs=finite and not periodic and (lo-80<left or hi-80+512>right)
   reason='bounded band'if needs else'isolated decoration'if art_right-art_left<width else'cyclic/independent scroll'if hi-lo>=512 or periodic else'original travel already fits'
   rigid=registration[(stage,layer)]['registered_with_terrain'] or layer in row.get('joined_terrain_layers',[])
   if rigid:
    needs=False;reason='Original fixed registration with terrain; do not independently reposition joined scenery'
   profile=dict(stage=stage,code_fingerprint=fingerprint(code.read_bytes()[:64]),layer=layer,art_left=left,art_right=right,raw_art_left=art_left,raw_art_right=art_right,scroll_lo=lo,scroll_hi=hi,camera_inset=row.get('camera_inset',64),enabled=needs,reason=reason,registered_with_terrain=rigid)
   key=(stage,layer)
   if key in profiles and profiles[key]!=profile:raise ValueError('Inconsistent stage aliases '+name)
   profiles[key]=profile;layer_rows.append(profile)
  proof.append(dict(route=row['name'],profiles=layer_rows,original_module_sha256=sha(code),capture_sha256=row['captures'],native_scale=True))
 values=sorted(profiles.values(),key=lambda p:(p['stage'],p['layer']))
 text=['// Independent finite bands only. Original rigid terrain registration is preserved.','#pragma once','#include <stdint.h>','typedef struct alpha_saturn_background_profile {uint32_t code;unsigned layer,left,right,lo,hi,camera_inset;} alpha_saturn_background_profile;','static const alpha_saturn_background_profile alpha_saturn_background_profiles[]={']
 for r in values:
  if r['enabled']:text.append('{0x%08xu,%u,%u,%u,%u,%u,%u}, /* STG%02X NBG%u */'%(r['code_fingerprint'],r['layer'],r['art_left'],r['art_right'],r['scroll_lo'],r['scroll_hi'],r['camera_inset'],r['stage'],r['layer']))
 text+=['};']
 (ROOT/'src/saturn/background_profiles.h').write_text('\n'.join(text)+'\n')
 (ROOT/'reference/saturn_background_travel.json').write_text(json.dumps(dict(scope=f'Original GPU resources; all enabled non-world layers in {len(rows)} routes covering {len({p["stage"]for p in values})} original stage modules, three camera positions each. The two extra variants use private stage selection through the original loader. No CPU state resumed.',resident_stage_address='060B0000',fingerprint_bytes=64,profiles=values,routes=proof),indent=2)+'\n')
 (ROOT/'reference/saturn_terrain_registration.json').write_text(json.dumps(dict(scope='Original fixed-point scroll registers at measured positions, pooled across every original stage alias. A nonzero terrain-motion witness and constant relative phase are required; no runtime coincidence switches the policy.',stages=[dict(stage=stage,layer=layer,**witness)for (stage,layer),witness in sorted(registration.items())]),indent=2)+'\n')
 print(json.dumps(dict(routes=len(rows),stages=len({p['stage']for p in values}),inspected_layer_profiles=len(values),remapped_layer_profiles=sum(p['enabled']for p in values))))
if __name__=='__main__':main()
