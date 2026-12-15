"""Resolve actual compiler backends/configuration and driver-selected link inputs."""
import hashlib
from pathlib import Path
import re
import shlex
import shutil
import subprocess

SOURCE_SHA256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest()

def _program(value):
    path=Path(shutil.which(str(value))or str(value)).resolve()
    return path if path.is_file()else None

def is_driver(command,version):
    name=Path(command).name.lower()
    if name in {'ar','llvm-ar','llvm-ar.exe'}:return False
    return ('clang version' in version.lower()or 'gcc' in name or 'g++' in name
            or name in {'cc','c++'}or 'gcc' in Path(command).resolve().name)

def compiler_files(command,resolved,version):
    files=set()
    raw=resolved.read_bytes()[:4096]
    if raw.startswith(b'#!'):
        words=shlex.split(raw.splitlines()[0][2:].decode())
        if words and(path:=_program(words[0])):files.add(path)
    if resolved.name=='clang-target-wrapper.sh':
        if b'CLANG="$DIR/clang"'not in raw:raise ValueError('Unknown LLVM-MinGW wrapper compiler resolution')
        backend=(resolved.parent/'clang').resolve(strict=True);files.add(backend)
    configs=[Path(p.strip()).resolve(strict=True)for p in re.findall(r'^Configuration file:\s*(.+)$',version,re.M)]
    while configs:
        cfg=configs.pop()
        if cfg in files:continue
        files.add(cfg)
        for token in shlex.split(cfg.read_text(),comments=True):
            if token.startswith('@'):
                name=token[1:].replace('<CFGDIR>',str(cfg.parent));child=Path(name)
                configs.append((child if child.is_absolute()else cfg.parent/child).resolve(strict=True))
    name=resolved.name.lower()
    if 'gcc' in name or 'g++' in name:
        for tool in ['cc1','cc1plus','as']:
            value=subprocess.check_output([str(command),'-print-prog-name='+tool],text=True).strip()
            if path:=_program(value):files.add(path)
    files.discard(resolved)
    return sorted(files)

def link_driver_files(compiler,command,output,version):
    if not is_driver(compiler,version):return None
    dry=subprocess.run([*map(str,command),'-###'],capture_output=True,text=True,check=True)
    jobs=[]
    for line in(dry.stdout+'\n'+dry.stderr).splitlines():
        try:words=shlex.split(line)
        except ValueError:continue
        if not words:continue
        name=Path(words[0]).name.lower()
        if (name in {'ld','ld.lld','ld.gold','lld','lld-link','collect2','ld.exe','ld.lld.exe'}
                or name.endswith('-ld'))and _program(words[0]):jobs.append(words)
    if not jobs:raise ValueError('Compiler did not expose a link job for provenance')
    files=set();dirs=[];libraries=[];sysroot=None;output=Path(output).resolve()
    skip_next=False
    for words in jobs:
        files.add(_program(words[0]))
        for n,word in enumerate(words[1:],1):
            if skip_next:skip_next=False;continue
            if word in {'-o','-Map','--Map','--out-implib','--dependency-file'}:skip_next=True;continue
            if word.startswith(('-Map=','--Map=','--out-implib=','--dependency-file=')):continue
            if word.startswith('--sysroot='):sysroot=word.split('=',1)[1]
            if word=='-L'and n+1<len(words):dirs.append(words[n+1]);skip_next=True;continue
            if word.startswith('-L')and len(word)>2:dirs.append(word[2:]);continue
            if word=='-l'and n+1<len(words):libraries.append(words[n+1]);skip_next=True;continue
            if word.startswith('-l')and len(word)>2:libraries.append(word[2:]);continue
            candidate=Path(word)
            if candidate.is_file()and candidate.resolve()!=output:files.add(candidate.resolve())
            if '='in word:
                candidate=Path(word.split('=',1)[1])
                if candidate.is_file()and candidate.resolve()!=output:files.add(candidate.resolve())
        if Path(words[0]).name=='collect2':
            value=subprocess.check_output([str(compiler),'-print-prog-name=ld'],text=True).strip()
            if path:=_program(value):files.add(path)
    search=[Path(str(d).replace('=',sysroot or'',1)if str(d).startswith('=')else d).resolve()for d in dirs]
    for name in sorted(set(libraries)):
        names=[name[1:]]if name.startswith(':')else['lib'+name+'.so','lib'+name+'.a','lib'+name+'.dll.a',name+'.lib']
        found=False
        for directory in search:
            for filename in names:
                path=directory/filename
                if path.is_file():files.add(path.resolve());found=True
        if not found:
            for filename in names:
                value=subprocess.check_output([str(compiler),'-print-file-name='+filename],text=True).strip()
                if Path(value).is_file():files.add(Path(value).resolve());found=True
        if not found:raise ValueError('Could not bind linker-selected library: '+name)
    # GNU libc and similar .so files may be linker scripts rather than ELF.
    # Bind their referenced objects as well as the script bytes.
    pending=list(files);seen=set()
    while pending:
        path=pending.pop()
        if path in seen:continue
        seen.add(path)
        data=path.read_bytes()[:65536]
        if data.startswith((b'\x7fELF',b'!<arch>'))or b'GROUP'not in data and b'INPUT'not in data:continue
        text=data.decode(errors='ignore')
        for token in re.findall(r'[^\s()]+',text):
            if token.startswith('/'):
                child=Path(token)
                if child.is_file()and child.resolve()not in files:files.add(child.resolve());pending.append(child.resolve())
    files.discard(output)
    return sorted(files)
