"""Immutable Alpha nonbattle candidate and original-input before/after evidence."""
import argparse
import hashlib
import json
import tarfile
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
from cache_beta134_build import metadata
from build_cache_guard import verify_link

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('action',choices=['save','restore']);args=p.parse_args()
    archive=ROOT/'cache/build/alpha152_build.tar.xz';record=ROOT/'reference/alpha152_build_cache.json'
    if args.action=='restore':
        row=json.loads(record.read_text())['archive'];assert sha(archive)==row['sha256']
        with tarfile.open(archive) as cache:
            manifest=json.load(cache.extractfile('BUILD_CACHE.json'))
            for a in manifest['anchors']:assert sha(ROOT/a['path'])==a['sha256']
            for r in manifest['files']:
                rel=Path(r['path']);assert not rel.is_absolute() and '..' not in rel.parts
                b=cache.extractfile(r['path']).read();assert len(b)==r['bytes'] and hashlib.sha256(b).hexdigest()==r['sha256']
                dest=ROOT/rel;dest.parent.mkdir(parents=True,exist_ok=True)
                if dest.is_symlink():dest.unlink()
                dest.write_bytes(b);dest.chmod(r['mode'])
        print('Alpha152 candidate/evidence restored. Builders must revalidate current inputs.');return
    assert not archive.exists() and not record.exists()
    for name in ['build/collection_windows/AlphaAnthology.exe','build/collection_review_native/alpha_nonbattle_capture']:verify_link(ROOT/name)
    anchors=[];baseline={}
    for parent_name in ['test149_build.tar.xz','hyper_reference146_build.tar.xz']:
        parent=ROOT/'cache/build'/parent_name
        for a in metadata(parent).get('anchors',[])+[dict(path=parent.relative_to(ROOT).as_posix(),sha256=sha(parent))]:
            if a not in anchors:anchors.append(a)
    for a in anchors:
        f=ROOT/a['path'];assert sha(f)==a['sha256']
        for r in metadata(f)['files']:baseline[('build/collection_windows/' if f.name=='collection_windows_aot.tar.xz' else '')+r['path']]=r['sha256']
    files=[]
    for folder in ['collection_windows','collection_review_native']:
        for f in sorted((ROOT/'build'/folder).glob('*')):
            if f.is_file() and (f.suffix in {'.o','.d','.sha256','.json'} or f.name in ['AlphaAnthology.exe','alpha_nonbattle_capture']) and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f):files.append(f)
    cold=ROOT/'build/alpha152/cold';assert cold.is_dir()
    files.extend([cold/'before-capture',cold/'neutral.txt',ROOT/'build/alpha152/Before_Test_Source.cpp'])
    proof=json.loads((ROOT/'evidence/alpha152/Nonbattle_Verification.json').read_text())
    selected={}
    def keep(folder,name):selected.setdefault(folder,set()).add(name)
    for folder,fields in [('attract-before',4800),('attract-after',4800),('results-before',12000),('results-after',12000),('attract-original-before',4800),('attract-original-after',4800)]:
        for f in range(0,fields,60):keep(folder,f'{f}-original.ppm')
    for folder in ['attract-before','attract-after']:
        for f in sorted(set(proof['title_center_frames_exact']+[540,900,1260,1620,1860,2100,2940,4320])):keep(folder,f'{f}-wide.ppm')
    previous=[line.split() for line in (cold/'results-before/trace.txt').read_text().splitlines()]
    fields=[f for f in range(0,12000,60) if previous[f][1:4]==['2','4','4'] and previous[f][5]=='224']
    for folder in ['results-before','results-after']:
        for f in sorted(set(fields+[780,840,1080,6180,6480,7440,7620,7920])):keep(folder,f'{f}-wide.ppm')
    for f in [600,720,840,1080,1320]:keep('two-players-after',f'{f}-wide.ppm')
    for folder in ['attract-before','attract-after','results-before','results-after','attract-original-before','attract-original-after','two-players-after']:
        keep(folder,'trace.txt');keep(folder,'run.log')
    for folder,names in sorted(selected.items()):files.extend(cold/folder/n for n in sorted(names))
    files.extend(sorted((ROOT/'build').glob('alpha152-windows*.log')))
    row=write_cache(archive.name,files,dict(anchors=anchors,platform='Windows x64 Alpha nonbattle candidate; private native cold-input evidence',content_bound_objects_and_links=True,windows_runtime_execution=False),checkpoint=152)
    record.write_text(json.dumps(dict(source_checkpoint=152,shipping=False,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2))

if __name__=='__main__':main()
