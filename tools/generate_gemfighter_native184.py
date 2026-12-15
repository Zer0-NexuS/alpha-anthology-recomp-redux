"""Generate/check Gem's native code with source-pinned original menu bridge sites."""
import argparse,hashlib,json,re,subprocess,sys
from pathlib import Path
from verified_module import ROOT,load_module
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def records(paths):return{p.relative_to(ROOT).as_posix():sha(p)for p in sorted(paths)}
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--check',action='store_true');a=p.parse_args()
    folder=ROOT/'cache/anthology/recovered_ro7';out=ROOT/'cache/aot/gemfighter';receipt=ROOT/'reference/gemfighter_native_aot184.json'
    assert sha(folder/'program.bin')=='b57c3bfbec052d50aacfa6d21953b5f414ed01c713da16a92965d31f76e32255'
    base=folder/'service_hooks.txt';hooks=ROOT/'src/gemfighter_native_hooks184.txt'
    expected={int(x,16)for x in base.read_text().split()}|{0x1c216,0x1c228,0x58d50,0x58df4,0x58e4e,0x5a0ac}
    text=''.join(f'{x:06x}\n'for x in sorted(expected))
    if a.check:assert hooks.read_text()==text
    else:hooks.write_text(text)
    subprocess.run([sys.executable,str(ROOT/'tools/audit_gemfighter_native_hooks184.py')],check=True,stdout=subprocess.DEVNULL)
    module,_=load_module(536)
    inputs=[folder/'program.bin',folder/'entries_complete.txt',folder/'carte_image.txt',base,hooks,module,Path(__file__).resolve(),ROOT/'tools/audit_gemfighter_native_hooks184.py',*list((ROOT/'third_party/cps2recomp/tools').glob('*.py'))];before=records(inputs)
    if not a.check:
        subprocess.run([sys.executable,str(ROOT/'third_party/cps2recomp/tools/recomp.py'),'--program',str(folder/'program.bin'),'--entries',str(folder/'entries_complete.txt'),'--no-tables','--hooks',str(hooks),'--out',str(out)],check=True);assert records(inputs)==before
    outputs=records(list(out.glob('*.cpp'))+list(out.glob('*.h')));assert outputs
    text='\n'.join(p.read_text()for p in out.glob('native_*.cpp'));assert'c.Interpret('not in text
    present={int(x,16)for x in re.findall(r'HOOK\(0x([0-9a-fA-F]+)u\)',text)};assert expected<=present
    current={'inputs':before,'outputs':outputs,'required_hooks':sorted(expected),'interpreter_fallbacks':0,'original_program_unchanged':True}
    if a.check:assert json.loads(receipt.read_text())==current,'Stale Gem native code; regenerate with generate_gemfighter_native184.py'
    else:receipt.write_text(json.dumps(current,indent=2)+'\n')
    print('Gem Fighter original native menu/service generation verified by content')
if __name__=='__main__':main()
