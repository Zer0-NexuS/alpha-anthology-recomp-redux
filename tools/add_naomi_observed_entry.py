#!/usr/bin/env python3
"""Compile an observed original-image entry with a runtime identity guard."""
import argparse,hashlib,json,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('address',type=lambda x:int(x,16));p.add_argument('from_pc');p.add_argument('log',type=Path);a=p.parse_args()
 text=a.log.read_text();assert f'Uncompiled NAOMI target {a.address:08X} from {int(a.from_pc,16):08X}'in text
 image=ROOT/'cache/naomi/upper/game_0_8c021000.bin';data=image.read_bytes();offset=a.address-0x8c021000;assert a.address%2==0 and 0<=offset<len(data)-128;prefix=data[offset:offset+128]
 captured=re.search(r'NAOMI_TRACE_TARGET from='+f'{int(a.from_pc,16):08x}'+r' target='+f'{a.address:08x}'+r' bytes=([0-9a-f]{256})',text)
 if captured:assert bytes.fromhex(captured[1])==prefix,'Observed live target differs from original game source'
 guard=ROOT/'reference/naomi_guarded_entries.json';r=json.loads(guard.read_text());assert sha(image)==r['image_sha256'];address=f'{a.address:08x}'
 if not any(x['address']==address for x in r['entries']):r['entries'].append(dict(address=address,from_pc=a.from_pc.lower(),prefix_sha256=hashlib.sha256(prefix).hexdigest(),observed_log_sha256=sha(a.log),runtime_prefix_previously_captured=bool(captured)));guard.write_text(json.dumps(r,indent=2)+'\n')
 seed=ROOT/'cache/naomi/upper/extra_entries.txt';seeds={int(s.split('#')[0].strip(),0)for s in seed.read_text().splitlines()if s.split('#')[0].strip()};seeds.add(a.address);seed.write_text('\n'.join(hex(v)for v in sorted(seeds))+'\n');seeds=[0x8c021000,*sorted(seeds)]
 t=ROOT/'build/naomi_native_services/dream-translate';out=ROOT/'cache/aot/naomi'
 subprocess.run([str(t),'discover','--image',str(image),'--base','0x8c021000','--no-sweep','--no-pointers',*[v for s in seeds for v in ['--entry',hex(s)]],'--out',str(out/'functions.json')],check=True)
 subprocess.run([str(t),'emit','--image',str(image),'--base','0x8c021000','--functions',str(out/'functions.json'),'--no-fold','--out',str(out/'upper.cpp'),'--header',str(out/'upper.h')],check=True)
 signature=hashlib.sha256(data+repr(seeds).encode()+t.read_bytes()).hexdigest();(out/'codegen.json').write_text(json.dumps(dict(signature=signature,seeds=seeds,literal_folding=False,interpreter_fallback=False),indent=2)+'\n')
 subprocess.run(['python3',str(ROOT/'tools/generate_naomi_native_services.py')],check=True)
if __name__=='__main__':main()
