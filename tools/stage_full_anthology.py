"""Restore the verified Windows Anthology installation and layer current files."""
from collections import Counter
from hashlib import file_digest
from pathlib import Path, PurePosixPath
from zipfile import ZipFile
import json
import shutil

task=Path(__file__).resolve().parent
root=task.parents[1]
target=task/'full_anthology_install'
target.mkdir(exist_ok=True)
layers=(
    (root/'recovery/beta01_managed/Alpha_Anthology_Beta_01_Windows_x64.zip',
     '50ccff63b38f9139b3320022f51c2bf6795500170d3c813ba355848519cf5dde'),
    (next((root/'recovery/beta21_exact').glob('*.zip')),
     'be5cc72dcec85c26028508ab424f56c6a4e429fabc1ff6a0b63b7a6461767def'),
    (next((root/'recovery').glob('*Patch_22*.zip')), None),
    (next((root/'recovery').glob('*Test30*.zip')), None),
    (root/'recovery/HYPER_MAX_Windows_x64_Development.zip', None),
)

def digest(path):
    with path.open('rb') as file:
        return file_digest(file,'sha256').hexdigest()

case_names={}
pack_sizes={}
records=[]
for path, expected in layers:
    actual=digest(path)
    if expected is not None and actual != expected:
        raise ValueError(f'Baseline archive identity differs: {path.name}')
    with ZipFile(path) as archive:
        for entry in archive.infolist():
            name=entry.filename
            relative=PurePosixPath(name)
            if entry.is_dir() or relative.parts[0].casefold() in {'verification','screenshots'}:
                continue
            if relative.is_absolute() or '..' in relative.parts or '\\' in name or ':' in name:
                raise ValueError(f'Invalid member: {name}')
            if not (relative.parts[0].casefold() in {'data','licenses'} or
                    len(relative.parts)==1 and (relative.suffix.lower() in {'.exe','.dll','.cmd'})):
                continue
            if path==layers[-1][0] and name=='AlphaAnthology.exe':
                continue
            if relative.parts[0].casefold()=='licenses':
                relative=PurePosixPath('licenses')/PurePosixPath(*relative.parts[1:])
            name=relative.as_posix()
            destination=target/case_names.setdefault(name.casefold(),name)
            destination.parent.mkdir(parents=True,exist_ok=True)
            with archive.open(entry) as read, destination.open('wb') as write:
                shutil.copyfileobj(read,write,length=1024*1024)
            pack_sizes[destination.relative_to(target).as_posix()]=entry.compress_size
    records.append({'archive':path.name,'sha256':actual})

max_data=target/'data/hyper-max'
for path in sorted((task/'staged_install/data/hyper-max').rglob('*')):
    relative=path.relative_to(task/'staged_install/data/hyper-max')
    if not path.is_file() or 'audio' in relative.parts:
        continue
    final=max_data/relative
    final.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(path,final)
    pack_sizes[final.relative_to(target).as_posix()]=int(path.stat().st_size*.55)
audio=target/'data/hyper/audio'
audio.mkdir(parents=True,exist_ok=True)
for path in (task/'native_probe_audio').iterdir():
    if path.is_file() and not path.is_symlink():
        shutil.copyfile(path,audio/path.name)
        pack_sizes[(audio/path.name).relative_to(target).as_posix()]=path.stat().st_size
codecs=audio/'codecs'
codecs.mkdir(exist_ok=True)
opus=target/'data/handheld/retroarch/libopus-0.dll'
shutil.copyfile(opus,codecs/opus.name)
notices=task/'windows_project/Alpha_Anthology/third_party/opus/AUTHORS'
if notices.is_file():
    shutil.copyfile(notices,codecs/'Opus-AUTHORS.txt')
for name in ('AlphaAnthology.exe','AlphaMax.exe','AlphaPublicity.exe','AlphaSaturn.exe','AlphaNaomi.exe','AlphaDreamcast.exe','SDL3.dll','Start_Alpha_Anthology.cmd'):
    assert (target/name).is_file(), name
for name in ('alpha','alpha2','alpha2gold','zero2alpha','alpha3','upper','hyper','hyper-max','gemfighter'):
    for name2 in ('program.bin','graphics.bin','tables/carte.txt'):
        assert (target/'data'/name/name2).is_file(), f'{name}/{name2}'
(task/'full_source_layers.json').write_text(json.dumps({'sources':records,'compressed_size_estimates':pack_sizes},indent=2)+'\n')
print('Restored',len(pack_sizes),'files',sum(pack_sizes.values()),'estimated ZIP bytes')
print('Game-data roots',Counter('/'.join(p.split('/')[:2]) for p in pack_sizes if p.startswith('data/')).most_common(26))
