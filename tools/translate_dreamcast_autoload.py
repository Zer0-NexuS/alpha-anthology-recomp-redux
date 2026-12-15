#!/usr/bin/env python3
"""Bake the native startup atlas in English using the supplied menu font coverage.

Offline only. The player uploads the original-format PVR and renders it on GPU.
Japanese resources, message state transitions and the START-button art stay intact.
"""
import hashlib,json,re,struct
from pathlib import Path
from PIL import Image,ImageChops
from build_naomi_check import ROOT

LINES={0:'AUTO-LOADING...',1:'USING THE VMU IN PORT A1.',2:'SAVE DATA LOADED.',3:'NO VMU IS INSERTED.',4:'NOT ENOUGH FREE BLOCKS.',5:'SAVING REQUIRES A VMU WITH',6:'AT LEAST 24 FREE BLOCKS.',7:'PRESS START TO PLAY WITHOUT',8:'AUTOMATIC SAVING.',9:'SAVE DATA COULD NOT BE LOADED.',10:'CHECK THE VMU IN PORT A1.',11:'PRESS START TO TRY AGAIN.',13:'NO SYSTEM SAVE FILE WAS FOUND.',14:'NO DATA WAS LOADED.'}
def sha(b):return hashlib.sha256(b).hexdigest()
def glyphs():
 src=(ROOT/'third_party/RecompHostKit/assets/menu_fonts.inc').read_text();body=src.split('menu_font_small[]={',1)[1].split('};',1)[0];data=bytes(map(int,re.findall(r'\d+',body)));at=0
 def word():
  nonlocal at
  n=struct.unpack_from('>H',data,at)[0];at+=2;return n
 height=word();out={}
 for code in range(32,127):
  advance,width,bearing=word(),word(),word();bearing=bearing-65536 if bearing>=32768 else bearing;mask=Image.frombytes('L',(width,height),data[at:at+width*height])if width else None;at+=width*height;out[chr(code)]=(advance,bearing,mask)
 assert at==len(data);return height,out,sha(data)
def spread(v):
 out=0
 for bit in range(9):out|=((v>>bit)&1)<<(bit*2)
 return out

def generate():
 path=ROOT/'cache/dreamcast/zero3ms/INIT.PAC';pac=path.read_bytes();assert struct.unpack_from('<I',pac)[0]==2
 before=pac[135168:135168+524320];assert before[:4]==b'GBIX'and before[16:20]==b'PVRT';assert before[24:32]==bytes.fromhex('0201000000020002')
 # This payload was observed byte-identical in the native VRAM startup atlas.
 pixels=[]
 for y in range(512):
  for x in range(512):pixels.append(struct.unpack_from('<H',before,32+2*(spread(y)|(spread(x)<<1)))[0])
 mask=Image.new('L',(512,512));h,font,font_sha=glyphs()
 for row,text in LINES.items():
  width=sum(font[c][0]for c in text);line=Image.new('L',(width+16,h));cursor=8
  for c in text:
   advance,bearing,glyph=font[c]
   if glyph is not None:
    layer=Image.new('L',line.size);layer.paste(glyph,(cursor+bearing,0));line=ImageChops.lighter(line,layer)
   cursor+=advance
  box=line.getbbox();assert box;line=line.crop(box)
  factor=min(1.,480/line.width,26/line.height)
  if factor<1:line=line.resize((round(line.width*factor),round(line.height*factor)),Image.Resampling.LANCZOS)
  mask.paste(line,((512-line.width)//2,row*32+(32-line.height)//2))
 coverage=mask.tobytes();after=bytearray(before)
 for y in range(512):
  for x in range(512):
   if y//32 in (12,15):continue
   alpha=(coverage[y*512+x]*15+127)//255;value=(alpha<<12)|0xfff if alpha else 0
   struct.pack_into('<H',after,32+2*(spread(y)|(spread(x)<<1)),value)
 # All native data outside this PVR payload and the original yellow START row
 # remain exactly original; language selection gates the resource adaptation.
 assert before[:32]==after[:32]
 out=ROOT/'cache/dreamcast/english_donor';old=out/'INIT_PAC_10001401_japanese.bin';new=out/'INIT_PAC_10001401_english.bin';old.write_bytes(before);new.write_bytes(after)
 files=json.loads((ROOT/'reference/dreamcast_original_files.json').read_text());entry=next(r for r in files if r['path']=='/INIT.PAC')
 record=dict(name='/INIT.PAC',key='10001401',lba=entry['lba'],file_offset=135168,bytes=len(before),original_sha256=sha(before),english_sha256=sha(after),original_source=str(old.relative_to(ROOT)),english_source=str(new.relative_to(ROOT)),original_pac_sha256=sha(pac),font='Bundled Barlow Condensed coverage',font_coverage_sha256=font_sha,font_license='third_party/RecompHostKit/licenses/Barlow-OFL.txt',lines={str(k):v for k,v in LINES.items()},all_nine_message_states_translated=True,pvr_header_unchanged=True,original_start_row_preserved=True,offline_generation_only=True,runtime_cpu_rasterizer=False)
 (ROOT/'reference/dreamcast_autoload_english.json').write_text(json.dumps(record,indent=2)+'\n');print('Translated native startup atlas:9message states; START artwork preserved')
if __name__=='__main__':generate()
