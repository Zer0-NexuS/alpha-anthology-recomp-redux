"""Compile every handler in Alpha's proven original QSound dispatch tables."""
import argparse,hashlib,json,re,struct,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
TABLES=[(0x2d3,8,0x2ca,0x2d2),(0x61b,8,0x612,0x61a),(0x806,16,0x7fa,0x805),(0xd5f,32,0xd53,0xd5e),(0x1158,8,0x114f,0x1157),(0x133a,6,0x132e,0x1339)]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def records(paths):return{p.relative_to(ROOT).as_posix():sha(p)for p in sorted(paths)}
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args();program=ROOT/'cache/anthology/recovered_ro1/qsound_fixed.bin';seed=ROOT/'cache/anthology/recovered_ro1/sound_entries.txt';out=ROOT/'cache/aot/alpha_sound';receipt=ROOT/'reference/alpha_sound_aot.json'
 assert sha(program)=='a547cf0a00bd062a1a3f14aaa9a01a9570e1bc5b3f55f6587a7c35df75c2233d';b=program.read_bytes();assert len(b)==0x8000
 entries={int(x,16)for x in seed.read_text().split()};tables=[]
 sys.path.insert(0,str(ROOT/'third_party/cps2recomp/tools'));import z80
 for table,count,reader,jump in TABLES:
  assert b[reader:reader+3]==b'\x11'+struct.pack('<H',table)and b[jump]==0xe9,'Original QSound dispatch reader changed'
  targets=list(struct.unpack_from('<'+'H'*count,b,table));assert min(targets)==table+2*count,'Original QSound table/code boundary changed'
  for target in targets:assert table+2*count<=target<0x8000 and not z80.decode(b,target).interp
  entries.update(targets);tables.append(dict(table=table,count=count,reader=reader,jump=jump,bytes=b[table:table+2*count].hex(),targets=targets))
 inputs=[program,seed,Path(__file__).resolve(),*list((ROOT/'third_party/cps2recomp/tools').glob('*.py'))];before=records(inputs)
 if not a.check:
  combined=ROOT/'cache/aot/alpha_sound_entries.with_tables.txt';combined.write_text(''.join(f'{x:04X}\n'for x in sorted(entries)))
  subprocess.run([sys.executable,str(ROOT/'third_party/cps2recomp/tools/recompz80.py'),'--program',str(program),'--entries',str(combined),'--out',str(out),'--strict-native'],check=True);assert records(inputs)==before
 outputs=records(list(out.glob('*.cpp'))+list(out.glob('*.h')));assert outputs
 text='\n'.join(p.read_text()for p in out.glob('*.cpp'));assert 'c.Interpret('not in text,'QSound runtime decoder fallback'
 present={int(x,16)for x in re.findall(r'\{0x([0-9A-Fa-f]+),\s*zfn_', (out/'z80_table.cpp').read_text())};assert entries<=present,('Missing statically compiled QSound callback',sorted(entries-present))
 current=dict(inputs=before,outputs=outputs,original_dispatch_tables=tables,required_native_entries=sorted(entries),runtime_decoder_fallbacks=0)
 if a.check:assert json.loads(receipt.read_text())==current,'Stale Alpha QSound native code: run tools/generate_alpha_sound.py'
 else:receipt.write_text(json.dumps(current,indent=2)+'\n')
 print('Alpha QSound: all78 slots from six original dispatch tables compiled and content checked')
if __name__=='__main__':main()
