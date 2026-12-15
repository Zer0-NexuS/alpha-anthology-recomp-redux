#!/usr/bin/env python3
"""Translate the owner's Dreamcast executable and its original copied vectors."""
import argparse,hashlib,json,re,subprocess
from pathlib import Path
from sh4_native_adapters import adapt
from dreamcast_english_adapters import adapt_english
from dreamcast_menu_adapters import adapt_menu
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 parser=argparse.ArgumentParser();parser.add_argument('--extensions',action='store_true');parser.add_argument('--append',action='store_true');args=parser.parse_args()
 image=ROOT/'cache/dreamcast/zero3ms/1ST_READ.BIN';data=image.read_bytes();assert sha(image)=='497b38ee883280be3dfc788fd2d4355ed583c1e9af84486a196bdf2b6dc4cca9';base=0x8c010000
 seeds={base};observations=[]
 for log in sorted([*(ROOT/'build/dreamcast_trace').glob('run*.log'),*(ROOT/'build/dreamcast_native').glob('*.log')]):
  for m in re.finditer(r'DC_TRACE_TARGET from=([0-9a-f]+) target=([0-9a-f]+) bytes=([0-9a-f]+)',log.read_text()):
   target=(int(m[2],16)&0x1fffffff)|0x80000000;offset=target-base
   if not 0<=offset<len(data)-128:continue
   prefix=bytes.fromhex(m[3]);first=int.from_bytes(prefix[:2],'little');assert prefix[:2]==data[offset:offset+2],hex(target)
   seeds.add(target);observations.append(dict(from_pc=m[1],target=f'{target:08x}',prefix_sha256=hashlib.sha256(prefix).hexdigest(),first_instruction=first))
 cache=ROOT/'cache/aot/dreamcast_zero3ms';cache.mkdir(parents=True,exist_ok=True);translator=ROOT/'build/naomi_native_services/dream-translate'
 # Restoring source must reproduce the frozen primary unit, independently of
 # transient trace logs. New callbacks belong in the separate extension units.
 primary_state=cache/'game-state.json'
 if not args.extensions and primary_state.exists():seeds={int(v,16)for v in json.loads(primary_state.read_text())['entries']}
 def emit(name,blob,address,entries):
  out=cache/(name+'.cpp');functions=cache/(name+'.json');signature=hashlib.sha256(blob.read_bytes()+repr(sorted(entries)).encode()+translator.read_bytes()).hexdigest();state=cache/(name+'-state.json')
  if not state.exists()or json.loads(state.read_text())['signature']!=signature:
   subprocess.run([str(translator),'discover','--image',str(blob),'--base',hex(address),'--no-sweep','--no-pointers',*[v for s in sorted(entries)for v in ['--entry',hex(s)]],'--out',str(functions)],check=True)
   subprocess.run([str(translator),'emit','--image',str(blob),'--base',hex(address),'--functions',str(functions),'--no-fold','--out',str(out)],check=True)
   state.write_text(json.dumps(dict(signature=signature,original_image_sha256=sha(blob),entries=[f'{s:08x}'for s in sorted(entries)],runtime_decoder=False),indent=2)+'\n')
  derived=cache/(name+'_native.cpp');text=adapt_menu(adapt_english(adapt(out.read_text())))
  if not derived.exists()or derived.read_text()!=text:derived.write_text(text)
  return derived
 if args.extensions:
  primary=json.loads((cache/'game.json').read_text());existing={int(r['entry'],0)for r in primary['functions']};
  if args.append:
   for previous in [cache/'extensions.json',*cache.glob('extra_[0-9][0-9][0-9].json'),*cache.glob('table_[0-9][0-9][0-9].json'),*cache.glob('exports_[0-9][0-9][0-9].json'),*cache.glob('imports_[0-9][0-9][0-9].json')]:
    if previous.exists():existing|={int(r['entry'],0)for r in json.loads(previous.read_text())['functions']}
  seeds-=existing
  extra=ROOT/'reference/dreamcast_extra_entries.json'
  if extra.exists():seeds|={int(v,16)for v in json.loads(extra.read_text())['entries']}
  if args.append:seeds-=existing
  if not seeds:print('All observed main-code entries are compiled');return
  extra.write_text(json.dumps(dict(original_sha256=sha(image),entries=[f'{v:08x}'for v in sorted(seeds)]),indent=2)+'\n')
  stem='extra_'+str(1+len(list(cache.glob('extra_[0-9][0-9][0-9].json')))).zfill(3)if args.append else'extensions'
  discovered=cache/(stem+'-discovered.json');functions=cache/(stem+'.json')
  subprocess.run([str(translator),'discover','--image',str(image),'--base',hex(base),'--no-sweep','--no-pointers',*[v for entry in sorted(seeds)for v in ['--entry',hex(entry)]],'--out',str(discovered)],check=True)
  rows=json.loads(discovered.read_text());rows['functions']=[r for r in rows['functions']if int(r['entry'],0)not in existing];functions.write_text(json.dumps(rows,indent=2)+'\n')
  out=cache/(stem+'.cpp');subprocess.run([str(translator),'emit','--image',str(image),'--base',hex(base),'--functions',str(functions),'--no-fold','--out',str(out)],check=True)
  (cache/(stem+'_native.cpp')).write_text(adapt_menu(adapt_english(adapt(out.read_text()))));print('Dreamcast extension functions:',len(rows['functions']));return
 main=emit('game',image,base,seeds)
 vectors=bytearray(0x1000);ranges=[(0x8c15e4a4,0,0x34),(0x8c15e410,0x100,0x3c),(0x8c15e410,0x400,0x3c),(0x8c15e448,0x600,0x60)];ram_path=ROOT/'build/dreamcast_trace/run01/ram-1200.bin';ram=ram_path.read_bytes()if ram_path.exists()else None
 vectorImage=ROOT/'cache/dreamcast/zero3ms/vectors.bin';retained_vectors=vectorImage.read_bytes()if vectorImage.exists()else None
 for source,dest,size in ranges:
  code=data[source-base:source-base+size]
  if ram is not None:assert ram[dest:dest+size]==code
  elif retained_vectors is not None:assert retained_vectors[dest:dest+size]==code
  vectors[dest:dest+size]=code
 vectorImage.write_bytes(vectors);irq=emit('vectors',vectorImage,0x8c000000,{0x8c000000,0x8c000100,0x8c000400,0x8c000600})
 record=dict(passed=True,game_sha256=sha(image),observations=len(observations),observed_unique_entries=len(seeds),copied_vectors=[dict(original=f'{a:08x}',destination=f'{0x8c000000+b:08x}',bytes=c)for a,b,c in ranges],no_literal_folding=True,no_pointer_or_instruction_sweep=True,native_control_transfer=True,native_ram_profile='16MiB Dreamcast',derived_sources={p.name:sha(p)for p in [main,irq]},runtime_cpu_decoder=False)
 (cache/'module.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
if __name__=='__main__':main()
