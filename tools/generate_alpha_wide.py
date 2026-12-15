"""Generate/check Alpha's own native camera/viewport callbacks by content."""
import argparse,hashlib,json,re,subprocess,sys
from pathlib import Path
from alpha_input_bridge180 import repair as repair_alpha_input
from alpha_versus_origin187 import repair as repair_alpha_versus
ROOT=Path(__file__).resolve().parents[1]
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def records(paths):return {p.relative_to(ROOT).as_posix():digest(p)for p in sorted(paths)}
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args();recovery=ROOT/'cache/anthology/recovered_ro1';out=ROOT/'cache/aot/alpha';receipt=ROOT/'reference/alpha_wide_aot.json';program=recovery/'program.bin'
 assert digest(program)=='e3eead1d3bd46b3a6667cc1778c4be373f012357fcf6d58dc16be940c5071f37'
 inputs=[program,recovery/'entries_complete.txt',recovery/'service_hooks.txt',ROOT/'src/wide_ro1_hooks.txt',ROOT/'tools/alpha_input_bridge180.py',ROOT/'tools/alpha_versus_origin187.py',ROOT/'cache/menu/native-options/alpha.module',Path(__file__).resolve(),*list((ROOT/'third_party/cps2recomp/tools').glob('*.py'))];before=records(inputs);hooks=set()
 for f in [recovery/'service_hooks.txt',ROOT/'src/wide_ro1_hooks.txt']:
  for line in f.read_text().splitlines():
   value=line.split('#')[0].strip()
   if value:hooks.add(int(value,16))
 if not a.check:
  combined=ROOT/'cache/aot/alpha_wide_hooks.txt';combined.write_text(''.join(f'{x:06X}\n'for x in sorted(hooks)))
  subprocess.run([sys.executable,str(ROOT/'third_party/cps2recomp/tools/recomp.py'),'--program',str(program),'--entries',str(recovery/'entries_complete.txt'),'--out',str(out),'--no-tables','--hooks',str(combined)],check=True);assert records(inputs)==before,'Alpha generation inputs changed'
  repair_alpha_input(out,apply=True)
  repair_alpha_versus(out,apply=True)
 repair_alpha_input(out,apply=False)
 repair_alpha_versus(out)
 outputs=records(list(out.glob('*.cpp'))+list(out.glob('*.h')));assert outputs
 text='\n'.join(f.read_text()for f in out.glob('native_*.cpp'));present={int(x,16)for x in re.findall(r'HOOK\(0x([0-9A-Fa-f]+)u\)',text)};assert hooks<=present,('Missing Alpha native callback',sorted(hooks-present));assert 'c.Interpret('not in text,'Alpha runtime interpreter fallback'
 current=dict(inputs=before,outputs=outputs,required_native_callbacks=sorted(hooks),interpreter_fallbacks=0)
 if a.check:assert json.loads(receipt.read_text())==current,'Stale Alpha native code: run tools/generate_alpha_wide.py'
 else:receipt.write_text(json.dumps(current,indent=2)+'\n')
 print('Alpha native generation inputs, outputs and every viewport/service callback verified by content')
if __name__=='__main__':main()
