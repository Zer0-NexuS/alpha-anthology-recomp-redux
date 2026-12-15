"""Source-pinned unified World Tour tile in selected and deselected states."""
import hashlib,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
FROZEN='170aae797de91d66c5540b2d48d750e32dd33e91c3d3eb30cbb8044701db15e5'
def adapt_menu(source):
 sites={0x8c0674e4:1,0x8c06753c:2}
 if not any(f'// 0x{pc:08x}:'in source for pc in sites):return source
 assert hashlib.sha256(source.encode()).hexdigest()==FROZEN,'Menu native source changed; re-audit height writes'
 image=(ROOT/'cache/dreamcast/zero3ms/1ST_READ.BIN').read_bytes();assert hashlib.sha256(image).hexdigest()=='497b38ee883280be3dfc788fd2d4355ed583c1e9af84486a196bdf2b6dc4cca9'
 old='alpha::naomi::memory::write16(m,c.r[4] + 26u, static_cast<std::uint16_t>(c.r[0]));'
 new='alpha::naomi::memory::write16(m,c.r[4] + 26u, alpha::dreamcast::world_tour_tile_height(m,c.r[4],c.r[0]));'
 for pc,count in sites.items():
  assert struct.unpack_from('<H',image,pc-0x8c010000)[0]==0x814d
  marker=f'// 0x{pc:08x}: mov.w r0,@(26,r4)';assert source.count(marker)==count
  source=source.replace(marker+'\n    '+old,marker+'\n    '+new)
  assert source.count(marker+'\n    '+new)==count
 # Both initialization and per-frame update set the native visibility byte93.
 # Suppress only the redundant lower-half object14, leaving navigation, source
 # registers, all other tiles and all palette offsets unchanged.
 for pc,register,object_register,count in [(0x8c0674b2,12,13,3),(0x8c06794c,3,4,1)]:
  assert struct.unpack_from('<H',image,pc-0x8c010000)[0]==((object_register<<8)|(register<<4)|4)
  marker=f'// 0x{pc:08x}: mov.b r{register},@(r0,r{object_register})'
  target=f'c.r[{object_register}]'
  old=f'alpha::naomi::memory::write8(m,{target} + c.r[0], static_cast<std::uint8_t>(c.r[{register}]));'
  new=f'alpha::naomi::memory::write8(m,{target} + c.r[0], alpha::dreamcast::world_tour_tile_visibility(m,{target},c.r[{register}]));'
  assert source.count(marker)==count
  assert source.count(marker+'\n    '+old)==count
  source=source.replace(marker+'\n    '+old,marker+'\n    '+new)
 return '#include "menu_layout.h"\n'+source
