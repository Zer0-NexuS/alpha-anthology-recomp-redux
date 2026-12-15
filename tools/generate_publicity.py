#!/usr/bin/env python3
"""Generate strict native PUBLICITY code from the owner's checked game archive."""
import argparse,hashlib,subprocess,sys,zipfile,re,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]


def generate_sound():
 from publicity_native_generation import sound_dispatch
 entries,_=sound_dispatch()
 cache=ROOT/'cache/publicity'
 combined=cache/'sound_entries.with_dispatch.txt'
 combined.write_text(''.join(f'{address:04x}\n' for address in sorted(entries)))
 subprocess.run([sys.executable,str(ROOT/'third_party/publicity-cps2recomp/tools/recompz80.py'),
                 '--program',str(cache/'sound.bin'),'--entries',str(combined),
                 '--out',str(ROOT/'cache/aot/publicity_sound'),'--strict-native'],check=True)


def main():
 p=argparse.ArgumentParser()
 modes=p.add_mutually_exclusive_group(required=True)
 modes.add_argument('--game',type=Path)
 modes.add_argument('--sound-only',action='store_true',help='Regenerate sound from the verified local source cache')
 a=p.parse_args()
 if a.sound_only:
  from publicity_native_generation import records,write
  receipt=json.loads((ROOT/'reference/publicity_native_generation.json').read_text())
  unchanged={key:value for key,value in receipt['outputs'].items() if '/publicity_sound/' not in key}
  assert records([ROOT/name for name in unchanged])==unchanged,'Existing main CPU generation differs'
  generate_sound()
  write()
  return
 cache=ROOT/'cache/publicity';cache.mkdir(parents=True,exist_ok=True)
 with zipfile.ZipFile(a.game)as z:
  for region,first,expected in [('usa','sfach/sfach23','fd7155f38eac76493cb183ef24320cd874f260c4d0e3ac4accb1e6d73441b57b'),('japan','sfzch23','7c59d29c071a3cd6ea8e0c5fe1bd703f62be8d50f91236f21546aca6daa6379b')]:
   # The retained merged set is read by CRC in the shipped loader. Offline input names are from this exact owner set.
   data=bytearray(b''.join(z.read(n)for n in [first,'sfza22','sfzch21','sfza20']));data[::2],data[1::2]=data[1::2],data[::2]
   assert hashlib.sha256(data).hexdigest()==expected;(cache/(region+'.bin')).write_bytes(data)
  (cache/'sound.bin').write_bytes(z.read('sfz_09.12a'))
 usa=(cache/'usa.bin').read_bytes();japan=(cache/'japan.bin').read_bytes();assert[i for i in range(len(usa))if usa[i]!=japan[i]]==[0xf41,0xf47]
 # The character-specific callback table has 13 long pointers, including an
 # RTS shared by two characters. A linear code guess cannot discover that RTS
 # because the preceding instruction is an unconditional JMP. Keep the entire
 # original table in the native closure, rather than a single observed path.
 callbacks={int.from_bytes(usa[at:at+4],'big')for at in range(0x1e084,0x1e0b8,4)}
 entries=ROOT/'reference/publicity_entries.txt'
 known={int(line.split('#')[0].strip(),16)for line in entries.read_text().splitlines()if line.split('#')[0].strip()}
 assert callbacks<=known,'PUBLICITY character callback missing from native entries: '+repr(sorted(callbacks-known))
 assert usa[0x1bac6:0x1bac8]==bytes.fromhex('4e75')
 base=ROOT/'third_party/publicity-cps2recomp/tools';mainout=ROOT/'cache/aot/publicity'
 from publicity_code_tables import close_mixed_tables
 guesses=[int(x,16)for x in(ROOT/'reference/publicity_code_closure.txt').read_text().split()[1:]]
 closed,relative=close_mixed_tables(usa,known,guesses,base)
 closed_entries=cache/'entries.with_callbacks.txt';closed_entries.write_text(''.join(f'{x:x}\n'for x in closed))
 (ROOT/'reference/publicity_indirect_tables.json').write_text(json.dumps(dict(program_sha256=hashlib.sha256(usa).hexdigest(),absolute_character_table='01E084..01E0B8',relative_tables=relative,derived_entries=closed),indent=2)+'\n')
 callbacks.update(t for row in relative for t in row['targets'])
 subprocess.run([sys.executable,str(base/'recomp.py'),'--program',str(cache/'usa.bin'),'--entries',str(closed_entries),'--out',str(mainout),'--limit','100000','--guess',str(ROOT/'reference/publicity_code_closure.txt')],check=True)
 for path in mainout.glob('native_*.cpp'):
  s=path.read_text()
  if 'c.Interpret(0x52A40u);' in s:
   assert usa[0x52a40:0x52a42]==bytes.fromhex('81c1')
   s=s.replace('c.Interpret(0x52A40u);','c.PublicitySignedDivide(0,uint16_t(c.d[1]),0x52A42u);')
  for at in (0xf3e,0xf44):
   marker=f'    // {at:06X}:'
   if marker in s:
    start=s.index(marker);stop=s.index('    }',start);piece=s[start:stop];assert piece.count('const uint32_t value = 0x2u;')==1
    piece=piece.replace('const uint32_t value = 0x2u;',f'const uint32_t value = (uint32_t(c.rom[0x{at+2:X}]) << 8) | c.rom[0x{at+3:X}]; // original region operand')
    s=s[:start]+piece+s[stop:]
  # Upstream's table finder sees eight data words as instructions. Reaching one is a hard error, never a decoder fallback.
  s=re.sub(r'c\.Interpret\((0x[0-9A-Fa-f]+u)\);',lambda m:'throw std::runtime_error("PUBLICITY reached non-code address '+m[1]+'");',s)
  path.write_text(s)
 from publicity_viewport_operands import adapt
 viewport_sites=adapt(usa,mainout)
 (ROOT/'reference/publicity_viewport_operands.json').write_text(json.dumps(dict(program_sha256=hashlib.sha256(usa).hexdigest(),sites=viewport_sites,artwork_substitution=False),indent=2)+'\n')
 native_table=(mainout/'native_table.cpp').read_text()
 for target in callbacks:
  assert re.search(r'\{0x'+f'{target:X}'+r', fn_',native_table),f'Uncompiled PUBLICITY callback {target:06X}'
 generate_sound()
 from publicity_native_generation import write
 write()
 print('PUBLICITY: original USA/Japan region operands retained; no runtime decoder calls in generated code')
if __name__=='__main__':main()
