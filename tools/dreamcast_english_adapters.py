"""Source-pinned Latin story parser adapter for original Matching Service AOT."""
import hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
EDITS={2348915362: ('c.r[3] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(alpha::naomi::memory::read16(m,c.r[12])))); c.r[12] += 2;',
              'c.r[3] = alpha::naomi::memory::read8(m,c.r[12]++); c.r[3] = alpha::dreamcast::english_line_inset(alpha::naomi::memory::read32(m,alpha::naomi::memory::read32(m,c.r[15])+44u),c.r[12],c.r[3]);'),
 2348915428: ('c.r[4] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(alpha::naomi::memory::read16(m,c.r[12])))); c.r[12] += 2;',
              'c.r[4] = alpha::naomi::memory::read8(m,c.r[12]++);'),
 2348915472: ('c.fr[3] += c.fr[15];', 'c.fr[3] += 8.0f;'),
 2348915540: ('c.r[0] &= 15u;', 'c.r[0] = (c.r[0]-1u)&31u;'),
 2348915544: ('c.r[0] <<= 2;', 'c.r[0] <<= 1;'),
 2348915560: ('c.r[0] &= 240u;', 'c.r[0] = (((c.r[0]-1u)>>5)+5u)*16u;'),
 2348915592: ('c.fr[3] += c.fr[13];', 'c.fr[3] += 0.03125f;'),
 2348915646: ('alpha::naomi::memory::write32(m,c.r[2], c.r[0]);', 'alpha::naomi::memory::write32(m,c.r[2], 1004u);'),
 2348915700: ('c.fr[1] += c.fr[2];', 'c.fr[1] += alpha::dreamcast::english_advance(alpha::naomi::memory::read32(m,alpha::naomi::memory::read32(m,c.r[15])+44u));'),
 2348915720: ('c.r[3] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(alpha::naomi::memory::read16(m,c.r[12])))); c.r[12] += 2;',
              'c.r[3] = alpha::naomi::memory::read8(m,c.r[12]++); c.r[3] = alpha::dreamcast::english_line_inset(alpha::naomi::memory::read32(m,alpha::naomi::memory::read32(m,c.r[15])+44u),c.r[12],c.r[3]);'),
 2349227098: ('c.r[0] += static_cast<std::uint32_t>(16);', 'c.r[0] += static_cast<std::uint32_t>(8);'),
 2349227110: ('c.r[2] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(alpha::naomi::memory::read16(m,c.r[5])))); c.r[5] += 2;',
              'c.r[2] = alpha::naomi::memory::read8(m,c.r[5]++);'),
 2349227120: ('c.r[2] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(alpha::naomi::memory::read16(m,c.r[5])))); c.r[5] += 2;',
              'c.r[2] = alpha::naomi::memory::read8(m,c.r[5]++);')}

EDITS[0x8c02df88]=('c.r[5] = static_cast<std::uint32_t>(15);','c.r[5] = static_cast<std::uint32_t>(7);')
EDITS[0x8c02dff0]=('c.r[3] <<= 1;','c.r[3] = alpha::dreamcast::english_victory_offset(c.r[0],c.r[5]);')

OPCODES={0x8c065c5a:0x7010,0x8c065c66:0x6255,0x8c065c70:0x6255,0x8c019aa2:0x63c5,0x8c019ae4:0x64c5,0x8c019b10:0xf3f0,0x8c019b54:0xc90f,0x8c019b58:0x4008,0x8c019b68:0xc9f0,0x8c019b88:0xf3d0,0x8c019bbe:0x2202,0x8c019bf4:0xf120,0x8c019c08:0x63c5}
OPCODES.update({0x8c02df88:0xe50f,0x8c02dff0:0x4300})

FROZEN={"c1fd897d76bb87b91b9fe435432a4e68ef4171eaa7d1ce3ce2b1c74f9f92af07","6a3d4e7b4475166885694ea50a36bb1e1da98ed93ba91adbea5162070c5ae124"}
def adapt_english(source):
 sites=[pc for pc in EDITS if f'// 0x{pc:08x}:' in source]
 if not sites:return source
 assert hashlib.sha256(source.encode()).hexdigest()in FROZEN,'Matching text source changed; re-audit before adaptation'
 image=(ROOT/'cache/dreamcast/zero3ms/1ST_READ.BIN').read_bytes()
 assert hashlib.sha256(image).hexdigest()=='497b38ee883280be3dfc788fd2d4355ed583c1e9af84486a196bdf2b6dc4cca9'
 donor=(ROOT/'cache/dreamcast/alpha3usa/1ST_READ.BIN').read_bytes();record=json.loads((ROOT/'reference/dreamcast_usa_input.json').read_text());assert hashlib.sha256(donor).hexdigest()==record['selected']['/1ST_READ.BIN']['sha256']
 assert struct.unpack_from('<H',donor,0x8c017646-0x8c010000)[0]==1004
 for pc in sites:
  assert struct.unpack_from('<H',image,pc-0x8c010000)[0]==OPCODES[pc]
  marker=f'// 0x{pc:08x}:';assert source.count(marker)==1;at=source.index(marker);begin=source.index('\n',at)+1;stop=source.index('\n',begin);line=source[begin:stop];old,new=EDITS[pc];assert old in line,(hex(pc),line)
  pointer=('alpha::naomi::memory::read32(m,0x8c02e04cu)'if pc in (0x8c02df88,0x8c02dff0)else 'alpha::naomi::memory::read32(m,c.r[4]+44u)'if pc>=0x8c060000 else'alpha::naomi::memory::read32(m,alpha::naomi::memory::read32(m,c.r[15])+44u)')
  condition='alpha::dreamcast::english_text('+pointer+')'
  source=source[:begin]+line.replace(old,'if('+condition+'){'+new+'}else{'+old+'}')+source[stop:]
 return '#include "language_resources.h"\n'+source
