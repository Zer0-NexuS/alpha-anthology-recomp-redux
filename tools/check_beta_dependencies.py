#!/usr/bin/env python3
"""Validate current Windows PE dependencies against the retained runtime DLL."""
from pathlib import Path
import argparse,hashlib,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--toolchain',type=Path,required=True)
 p.add_argument('--output',type=Path,required=True)
 a=p.parse_args();readobj=a.toolchain/'llvm-readobj'
 def read(flag,path):return subprocess.check_output([str(readobj),flag,str(path)],text=True)
 dll=ROOT/'third_party/RecompHostKit/vendor/windows/bin/SDL3.dll'
 exports=set(re.findall(r'  Name: (\S+)',read('--coff-exports',dll)))
 records=[]
 for name,folder in [('AlphaAnthology.exe','windows'),('AlphaMax.exe','max_windows'),('AlphaSaturn.exe','saturn_windows'),('AlphaNaomi.exe','naomi_windows')]:
  path=ROOT/'build'/folder/name;body=read('--coff-imports',path)
  if 'Format: COFF-x86-64' not in body:raise ValueError('Expected Windows x64: '+name)
  imports=re.findall(r'Import \{\n  Name: (\S+)',body)
  compiler_runtime=[s for s in imports if any(q in s.lower()for q in ['libgcc','libstdc++','libwinpthread','libc++'])]
  missing=[];symbols=[]
  for block in re.findall(r'Import \{(.*?)\n\}',body,re.S):
   if re.search(r'Name: SDL3.dll\b',block,re.I):
    symbols=re.findall(r'  Symbol: (\S+)',block)
    missing=sorted(set(symbols)-exports)
  if compiler_runtime or missing:raise ValueError(json.dumps(dict(binary=name,missing_sdl=missing,unpackaged=compiler_runtime)))
  records.append(dict(path=str(path.relative_to(ROOT)),sha256=hashlib.sha256(path.read_bytes()).hexdigest(),imports=imports,
                      sdl_symbols_verified=len(symbols),unpackaged_compiler_runtime_dependencies=compiler_runtime))
 result=dict(passed=True,windows_x64=True,records=records)
 a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,indent=2)+'\n')
 print(json.dumps(dict(passed=True,binaries=len(records),sdl_symbols_verified=[r['sdl_symbols_verified']for r in records])))

if __name__=='__main__':main()
