"""Generate or content-check Alpha2 native code with every viewport callback."""
import argparse,hashlib,json,re,subprocess,sys
from pathlib import Path
from repair_alpha2_condition_flags import alpha2_repair
from alpha2_input_bridge176 import repair as alpha2_input_repair
ROOT=Path(__file__).resolve().parents[1]
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def records(paths):return {p.relative_to(ROOT).as_posix():digest(p)for p in sorted(paths)}
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args()
 recovery=ROOT/'cache/anthology/recovered_ro8';out=ROOT/'cache/aot/alpha2';receipt=ROOT/'reference/alpha2_wide_aot.json'
 program=recovery/'program.bin';assert digest(program)=='b9bc7e9b309d88beed77d3bba0e8e96e2fa8c2ecdfb6b0e28c706d1a5cc83311'
 inputs=[program,recovery/'entries_complete.txt',recovery/'service_hooks.txt',ROOT/'src/wide_ro8_hooks.txt',Path(__file__).resolve(),ROOT/'tools/repair_alpha2_condition_flags.py',ROOT/'tools/alpha2_input_bridge176.py',ROOT/'tools/verified_module.py',ROOT/'evidence/anthology_afs_manifest.json',*list((ROOT/'third_party/cps2recomp/tools').glob('*.py'))]
 before=records(inputs)
 hooks=set()
 for f in [recovery/'service_hooks.txt',ROOT/'src/wide_ro8_hooks.txt']:
  for line in f.read_text().splitlines():
   value=line.split('#')[0].strip()
   if value:hooks.add(int(value,16))
 if not a.check:
  combined=ROOT/'cache/aot/alpha2_wide_hooks.txt';combined.write_text(''.join(f'{x:06X}\n'for x in sorted(hooks)))
  subprocess.run([sys.executable,str(ROOT/'third_party/cps2recomp/tools/recomp.py'),'--program',str(program),'--entries',str(recovery/'entries_complete.txt'),'--out',str(out),'--no-tables','--hooks',str(combined)],check=True)
  alpha2_repair(out,apply=True)
  alpha2_input_repair(out,apply=True)
  assert records(inputs)==before,'Native generation inputs changed during generation'
 outputs=records(list(out.glob('*.cpp'))+list(out.glob('*.h')));assert outputs,'Missing generated native code'
 text='\n'.join(f.read_text()for f in out.glob('native_*.cpp'))
 present={int(x,16)for x in re.findall(r'HOOK\(0x([0-9A-Fa-f]+)u\)',text)}
 assert hooks<=present,('Missing native viewport/service callbacks',sorted(hooks-present))
 assert 'c.Interpret('not in text,'Alpha2 code contains an interpreter fallback'
 current=dict(inputs=before,outputs=outputs,required_native_callbacks=sorted(hooks),interpreter_fallbacks=0,original_condition_repairs=[alpha2_repair(out)],original_input_bridge=alpha2_input_repair(out))
 if a.check:assert json.loads(receipt.read_text())==current,'Stale Alpha2 generated code: run tools/generate_alpha2_wide.py'
 else:receipt.write_text(json.dumps(current,indent=2)+'\n')
 print('Alpha2 native code: all callbacks present; generation inputs and outputs verified by content')
if __name__=='__main__':main()
