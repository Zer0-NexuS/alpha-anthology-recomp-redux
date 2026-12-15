#!/usr/bin/env python3
"""Repeat the Patch15 data/read/codec checks; visual capture acceptance is separate."""
import argparse,hashlib,json,struct,subprocess
from pathlib import Path
from build_naomi_check import ROOT,objects
from inventory_dreamcast_english import chunks
from prepare_dreamcast_selection_english import formations
from dreamcast_selection_tiles import tile_stream,unpack_tile,twiddle

def data_checks():
 ref=json.loads((ROOT/'reference/dreamcast_selection_english.json').read_text());a=chunks((ROOT/ref['english_source']).read_bytes());b=chunks((ROOT/ref['donor_source']).read_bytes())
 af=formations(a[0x1000008]['data']);bf=formations(b[0x1000008]['data']);at=tile_stream(a[0x2000008]['data']);bt=tile_stream(b[0x2000008]['data']);changed=set(ref['map_japanese_removal']['banner_frames']);decoded={}
 def raw(tiles,n):
  key=(id(tiles),n)
  if key not in decoded:decoded[key]=unpack_tile(tiles[n])
  return decoded[key]
 def cells(row):
  meta,d=row;out=[];i=0
  while len(out)<meta[0]*meta[1]:
   if d[i]>=128:out += [None]*(256-d[i]);i+=1
   else:out.append((int.from_bytes(d[i:i+2],'big'),d[i+2]));i+=3
  return out
 def pixel(tiles,cell,x,y):
  if cell is None:return None
  tile,attr=cell;n=twiddle(15-x if attr&64 else x,15-y if attr&128 else y);p=raw(tiles,tile)
  return(attr&63,(p[n//2]>>(4*(n&1)))&15)
 protected=unchanged=0
 for i,frame in enumerate(af):
  old=bf[ref['frame_mapping'][i]];assert frame[0]==old[0]
  if i not in changed:assert frame==old;unchanged+=1;continue
  ac,bc=cells(frame),cells(old)
  for y in range(18,32):
   for x in range(224):
    n=(y//16)*14+x//16;assert pixel(at,ac[n],x%16,y%16)==pixel(bt,bc[n],x%16,y%16);protected+=1
 assert at[:len(bt)]==bt
 for k in a:
  if k not in [0x1000008,0x2000008]:assert a[k]['data']==b[k]['data']
 result=dict(passed=True,matching_frames=len(af),donor_frames=len(bf),non_banner_formations_donor_exact=unchanged,map_banners_cleared=len(changed),english_and_lower_banner_pixels_compared_exact=protected,original_compressed_tiles_byte_exact=len(bt),new_offline_tiles=len(at)-len(bt),non_main_chunks_donor_exact=True,japanese_language_resource_read_unchanged=True,english_sha256=ref['english_sha256'],scope='Data and original tile codec checks; in-game review recorded separately.')
 (ROOT/'evidence/dreamcast15/Formation_Stream_Checks.json').write_text(json.dumps(result,indent=2)+'\n')
 work=ROOT/'build/dreamcast15';work.mkdir(parents=True,exist_ok=True)
 with(work/'tiles.fixture').open('wb')as out:
  for tile in at:out.write(struct.pack('<I',len(tile))+unpack_tile(tile)+tile)
 print(json.dumps(result,indent=2))

def native_checks():
 from build_dreamcast_session_replay import inputs
 _,include=inputs();record=json.loads((ROOT/'build/dreamcast_session_replay/build.json').read_text())
 obj=objects('g++',[ROOT/'tests/dreamcast_selection_tile_codec.cpp'],include,ROOT/'build/dreamcast_session_replay/objects',['-DDREAM_ARM7_NATIVE_ONLY=1'])[0]
 linked=[obj if r['source']=='tests/dreamcast_session_replay.cpp'else ROOT/r['path']for r in record['objects']]
 exe=ROOT/'build/dreamcast15/tile-codec';subprocess.run(['g++',*map(str,linked),'-L'+str(ROOT/'build/tools'),'-lalpha_chd','-Wl,-rpath,'+str(ROOT/'build/tools'),'-l:libvulkan.so.1','-l:libsodium.so.23','-pthread','-o',str(exe)],check=True)
 result=subprocess.check_output([str(exe),str(ROOT/'cache/dreamcast/zero3ms/1ST_READ.BIN'),str(ROOT/'build/dreamcast15/tiles.fixture')],text=True)
 (ROOT/'evidence/dreamcast15/Original_Tile_Decoder_Check.json').write_text(result);print(result)
 objs=[ROOT/r['path']for r in record['objects']if r['source']in ['src/dreamcast/language_resources.cpp','third_party/dream-recomp/runtime/src/mem/dc_memory.cpp']];assert len(objs)==2
 exe=ROOT/'build/dreamcast15/selection-resources';subprocess.run(['g++','-std=c++20','-O1','-I'+str(ROOT/'third_party/dream-recomp/runtime/include'),str(ROOT/'tests/dreamcast_selection_resources.cpp'),*map(str,objs),'-o',str(exe)],check=True)
 result=subprocess.check_output([str(exe),str(ROOT/'cache/dreamcast/zero3ms/SELECT.PAC'),str(ROOT/'cache/dreamcast/english_selection/SELECT_english.pac')],text=True)
 (ROOT/'evidence/dreamcast15/Selection_Read_Checks.json').write_text(result);print(result)

if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--native',action='store_true');args=p.parse_args();data_checks()
 if args.native:native_checks()
