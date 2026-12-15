"""Generate/check Zero2Alpha's own fingerprinted native viewport hooks."""
import argparse,hashlib,json,re,subprocess,sys
from pathlib import Path
from repair_alpha2_mash_flags import zero2alpha_repair
from zero2alpha_input_bridge178 import repair as select_bridge
ROOT=Path(__file__).resolve().parents[1]
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def records(paths):return {p.relative_to(ROOT).as_posix():digest(p)for p in sorted(paths)}
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args()
 recovery=ROOT/'cache/anthology/recovered_ro4';out=ROOT/'cache/aot/zero2alpha';receipt=ROOT/'reference/zero2alpha_wide_aot.json'
 program=recovery/'program.bin';assert digest(program)=='a6aa012d623a9f21403c7d292d4edc5710ae9a40fb55bd484e1719e7c405574a'
 inputs=[program,recovery/'entries_complete.txt',recovery/'service_hooks.txt',ROOT/'src/wide_ro4_hooks.txt',Path(__file__).resolve(),ROOT/'tools/repair_alpha2_mash_flags.py',ROOT/'tools/zero2alpha_input_bridge178.py',ROOT/'tools/verified_module.py',ROOT/'evidence/anthology_afs_manifest.json',*list((ROOT/'third_party/cps2recomp/tools').glob('*.py'))]
 before=records(inputs);hooks=set()
 for f in [recovery/'service_hooks.txt',ROOT/'src/wide_ro4_hooks.txt']:
  for line in f.read_text().splitlines():
   value=line.split('#')[0].strip()
   if value:hooks.add(int(value,16))
 if not a.check:
  combined=ROOT/'cache/aot/zero2alpha_wide_hooks.txt';combined.write_text(''.join(f'{x:06X}\n'for x in sorted(hooks)))
  subprocess.run([sys.executable,str(ROOT/'third_party/cps2recomp/tools/recomp.py'),'--program',str(program),'--entries',str(recovery/'entries_complete.txt'),'--out',str(out),'--no-tables','--hooks',str(combined)],check=True)
  zero2alpha_repair(out,apply=True)
  select_bridge(out,apply=True)
  assert records(inputs)==before,'Zero2Alpha generation inputs changed'
 outputs=records(list(out.glob('*.cpp'))+list(out.glob('*.h')));assert outputs
 text='\n'.join(f.read_text()for f in out.glob('native_*.cpp'))
 present={int(x,16)for x in re.findall(r'HOOK\(0x([0-9A-Fa-f]+)u\)',text)}
 assert hooks<=present,('Missing Zero2Alpha callback',sorted(hooks-present))
 assert 'c.Interpret('not in text,'Zero2Alpha runtime interpreter fallback'
 current=dict(inputs=before,outputs=outputs,required_native_callbacks=sorted(hooks),interpreter_fallbacks=0,original_condition_repairs=[zero2alpha_repair(out)],original_select_bridge=select_bridge(out))
 if a.check:assert json.loads(receipt.read_text())==current,'Stale Zero2Alpha native code: run tools/generate_zero2alpha_wide.py'
 else:receipt.write_text(json.dumps(current,indent=2)+'\n')
 print('Zero2Alpha generation inputs, outputs and every viewport/service callback verified by content')
if __name__=='__main__':main()
