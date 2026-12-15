"""Fingerprint and adapt CP Changer's native viewport instructions, not art."""
SITES={
 0x191FC:('6100042c','begin'),0x19246:('302e0046','right'),0x19264:('302e0044','left'),
 0x1DBA6:('906d0290','origin'),0x1DC66:('906d0290','origin'),0x1DC86:('906d0290','origin'),
 0x1DBF6:('04400180','width'),0x1DC8C:('04400180','width'),
 0x132BC:('06400040','padding'),0x13314:('06400040','padding'),
 0x132C0:('0c400200','cull_width'),0x13318:('0c400200','cull_width'),
 # Each native X writer compares and then saturates to the same right edge.
 0x107AC:('0c4001c0','object_right'),0x107B2:('303c01c0','object_right'),
 0x1083C:('0c4001c0','object_right'),0x10842:('303c01c0','object_right'),
 0x108DE:('0c4001c0','object_right'),0x108E4:('303c01c0','object_right'),
 0x1096A:('0c4001c0','object_right'),0x10970:('303c01c0','object_right'),
 0x109E4:('0c4001c0','object_right'),0x109EA:('303c01c0','object_right'),
 0x107B6:('024001ff','object_x_mask'),0x10846:('024001ff','object_x_mask'),
 0x108E8:('024001ff','object_x_mask'),0x10988:('024001ff','object_x_mask'),
 0x10A02:('024001ff','object_x_mask')}
def adapt(program,folder):
 import json,re
 seen=set();rows=[]
 for pc,(raw,kind)in SITES.items():
  assert program[pc:pc+4].hex()==raw,('CP Changer viewport instruction changed',hex(pc))
 for path in sorted(folder.glob('native_*.cpp')):
  text=path.read_text();changed=False
  for pc,(raw,kind)in SITES.items():
   marker=f'    // {pc:06X}:'
   if marker not in text:continue
   assert pc not in seen;start=text.index(marker);end=text.find('    // ',start+len(marker));end=len(text)if end<0 else end;piece=text[start:end]
   prefix='alpha::publicity::viewport::'
   if kind=='begin':piece=prefix+'BeginCamera(c);\n'+piece
   elif kind in ('right','left','origin'):
    old='const uint32_t value = R16(c, ea1);';assert piece.count(old)==1
    call=prefix+('Origin(c, R16(c, ea1))'if kind=='origin'else'End(c, R16(c, ea1), '+('true'if kind=='right'else'false')+')')
    piece=piece.replace(old,'const uint32_t value = '+call+';')
   else:
    old={'width':'0x180u','padding':'0x40u','cull_width':'0x200u','object_x_mask':'0x1FFu',
         'object_right':'0x1C0u'}[kind];assert piece.count(old)==1
    operand={'width':'FighterWidth','padding':'CullPadding','cull_width':'Width','object_x_mask':'ObjectXMask',
             'object_right':'ObjectRightLimit'}[kind]
    piece=piece.replace(old,prefix+operand+'(c, '+old+')')
   text=text[:start]+piece+text[end:];seen.add(pc);changed=True;rows.append(dict(pc=pc,original=raw,operand=kind))
  if changed:
   text=text.replace('#include "native.h"','#include "native.h"\n#include "../../../src/publicity/viewport_operands.h"',1);path.write_text(text)
 assert seen==set(SITES),('Missing compiled CP Changer viewport instructions',set(SITES)-seen)
 return sorted(rows,key=lambda r:r['pc'])
