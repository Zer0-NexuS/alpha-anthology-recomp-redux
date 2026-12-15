"""Generate or content-check the original Alpha3 native code and observed entries."""
import argparse,hashlib,json,re,subprocess,sys
from pathlib import Path
from prepare_ro3_program import verified_callbacks
ROOT=Path(__file__).resolve().parents[1]
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def records(paths):return {p.relative_to(ROOT).as_posix():digest(p)for p in sorted(paths)}
def check_targets(table,targets):
 for seed in targets:assert re.search(r'\{0x%X, fn_'%seed,table),f'Missing mandatory native target {seed:06x}'
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args()
 folder=ROOT/'cache/anthology/recovered_ro3';out=ROOT/'cache/aot/ro3';receipt=ROOT/'reference/ro3_native_aot.json'
 inputs=[folder/'program.bin',folder/'ext_a04000.bin',folder/'entries_complete.txt',folder/'carte_image.txt',ROOT/'reference/ro3_observed_entries.txt',ROOT/'reference/ro3_verified_callback_families.json',ROOT/'src/ro3_program.h',ROOT/'src/wide_ro3_hooks.txt',ROOT/'tools/prepare_ro3_program.py',ROOT/'tools/audit_alpha3_native_hooks181.py',Path(__file__).resolve(),*list((ROOT/'third_party/cps2recomp/tools').glob('*.py'))]
 subprocess.run([sys.executable,str(ROOT/'tools/audit_alpha3_native_hooks181.py')],check=True,stdout=subprocess.DEVNULL)
 before=records(inputs)
 if not a.check:
  subprocess.run([sys.executable,str(ROOT/'tools/prepare_ro3_program.py')],check=True)
  subprocess.run([sys.executable,str(ROOT/'third_party/cps2recomp/tools/recomp.py'),'--program',str(folder/'program_aot.bin'),'--entries',str(folder/'entries_native.txt'),'--no-tables','--hooks',str(ROOT/'src/wide_ro3_hooks.txt'),'--out',str(out)],check=True)
  assert records(inputs)==before,'Generation inputs changed during generation'
 outputs=records(list(out.glob('*.cpp'))+list(out.glob('*.h')));assert outputs
 text='\n'.join(p.read_text()for p in out.glob('native_*.cpp'))
 assert 'c.Interpret('not in text,'Interpreter fallback is forbidden'
 hooks={int(v,16)for v in (ROOT/'src/wide_ro3_hooks.txt').read_text().split()}
 present={int(v,16)for v in re.findall(r'HOOK\(0x([0-9A-Fa-f]+)u\)',text)}
 assert hooks<=present,'Missing native viewport hooks'
 seeds=[]
 for line in (ROOT/'reference/ro3_observed_entries.txt').read_text().splitlines():
  value=line.split('#',1)[0].strip()
  if value:seeds.append(int(value,16))
 family=verified_callbacks((folder/'program.bin').read_bytes())
 table=(out/'native_table.cpp').read_text()
 check_targets(table,set(seeds)|family)
 current=dict(inputs=before,outputs=outputs,observed_native_entries=seeds,verified_companion_callback_entries=sorted(family),required_hooks=sorted(hooks),interpreter_fallbacks=0)
 if a.check:assert json.loads(receipt.read_text())==current,'Stale Alpha3 native code: run tools/generate_ro3_native.py'
 else:receipt.write_text(json.dumps(current,indent=2)+'\n')
 print('Alpha3 native generation and observed targets verified by content')
if __name__=='__main__':main()
