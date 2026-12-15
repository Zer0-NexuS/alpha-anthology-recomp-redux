"""Generate/check Upper native code with fingerprinted original menu service hooks."""
import argparse,hashlib,json,re,subprocess,sys
from pathlib import Path
from verified_module import ROOT

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def records(paths):return{p.relative_to(ROOT).as_posix():sha(p)for p in sorted(paths)}
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args();folder=ROOT/'cache/anthology/recovered_ro5';out=ROOT/'cache/aot/ro5';receipt=ROOT/'reference/upper_native_aot182.json'
 pins={'program.bin':'87a1a6cc6350ffe19d177678fd7fa533b2f62287f507e4e2f34b93ee218680ee','entries_complete.txt':'cb3add1374b2d23622b71a77876fb83e3c181a7687a617bc75672e21bc006f3f','ext_b04000.bin':'5a9c0147dc2011a44be0e1c0b430edcbbca4962161db7690045cb9b6b9933ef4','ext_c80000.bin':'e13f2b3aa18a756fffd523b8cc02783dacdc5c3b52c10895b3efc064e10ab5ca'}
 for n,s in pins.items():assert sha(folder/n)==s,n
 end=0xc80000+(folder/'ext_c80000.bin').stat().st_size;image=bytearray(b'\xff')*end;image[:0x400000]=(folder/'program.bin').read_bytes()
 for base,n in [(0xb04000,'ext_b04000.bin'),(0xc80000,'ext_c80000.bin')]:data=(folder/n).read_bytes();image[base:base+len(data)]=data
 assert hashlib.sha256(image).hexdigest()=='9e7a4e6ee949936ccd562f89270a2ea101c824d4b95c9cd81e6bd18885b116d9'
 image_path=folder/'program_aot.bin'
 if not image_path.exists()or image_path.read_bytes()!=image:image_path.write_bytes(image)
 hooks=ROOT/'src/upper_native_hooks182.txt';base=ROOT/'src/wide_ro5_hooks.txt';expected={int(x,16)for x in base.read_text().split()}|{0x73ba,0x73c6,0x9e524,0x9e5c8,0x9e640,0x9f5da};assert{int(x,16)for x in hooks.read_text().split()}==expected
 subprocess.run([sys.executable,str(ROOT/'tools/audit_upper_native_hooks182.py')],check=True,stdout=subprocess.DEVNULL)
 inputs=[folder/n for n in pins]+[base,hooks,Path(__file__).resolve(),ROOT/'tools/audit_upper_native_hooks182.py',*list((ROOT/'third_party/cps2recomp/tools').glob('*.py'))];before=records(inputs)
 if not a.check:
  subprocess.run([sys.executable,str(ROOT/'third_party/cps2recomp/tools/recomp.py'),'--program',str(image_path),'--entries',str(folder/'entries_complete.txt'),'--no-tables','--hooks',str(hooks),'--out',str(out)],check=True);assert records(inputs)==before
 outputs=records(list(out.glob('*.cpp'))+list(out.glob('*.h')));assert outputs;text='\n'.join(p.read_text()for p in out.glob('native_*.cpp'));assert'c.Interpret('not in text
 present={int(x,16)for x in re.findall(r'HOOK\(0x([0-9a-fA-F]+)u\)',text)};assert expected<=present
 current={'inputs':before,'outputs':outputs,'required_hooks':sorted(expected),'source_program_aot_sha256':hashlib.sha256(image).hexdigest(),'interpreter_fallbacks':0}
 if a.check:assert json.loads(receipt.read_text())==current,'Stale Upper native code; regenerate with generate_upper_native182.py'
 else:receipt.write_text(json.dumps(current,indent=2)+'\n')
 print('Upper original native menu/service generation verified by content')
if __name__=='__main__':main()
