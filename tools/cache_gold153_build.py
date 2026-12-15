"""Gold menu candidate, changed content-bound objects and cold-input evidence."""
import argparse,hashlib,json,tarfile
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
from build_cache_guard import verify_link

def main():
    p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);p.add_argument('--checkpoint',type=int,default=154);a=p.parse_args()
    archive=ROOT/f'cache/build/gold{a.checkpoint}_build.tar.xz';record=ROOT/f'reference/gold{a.checkpoint}_build_cache.json'
    if a.action=='restore':
        row=json.loads(record.read_text())['archive'];assert sha(archive)==row['sha256']
        with tarfile.open(archive)as z:
            meta=json.load(z.extractfile('BUILD_CACHE.json'))
            for r in meta['anchors']:assert sha(ROOT/r['path'])==r['sha256']
            for r in meta['files']:
                rel=Path(r['path']);assert not rel.is_absolute() and '..'not in rel.parts
                b=z.extractfile(r['path']).read();assert len(b)==r['bytes']and hashlib.sha256(b).hexdigest()==r['sha256']
                f=ROOT/rel;f.parent.mkdir(parents=True,exist_ok=True)
                if f.is_symlink():f.unlink()
                f.write_bytes(b);f.chmod(r['mode'])
        print('Gold153 objects/Windows candidate/evidence restored; revalidate current dependencies.');return
    assert not archive.exists()and not record.exists()
    proof=json.loads((ROOT/'evidence/gold153/Nonbattle_Verification.json').read_text());assert proof['passed']
    for name in ['AlphaAnthology.exe']:verify_link(ROOT/'build/collection_windows'/name)
    verify_link(ROOT/'build/collection_review_native/gold_nonbattle_capture')
    parent=ROOT/'cache/build/alpha152_build.tar.xz'
    with tarfile.open(parent)as z:meta=json.load(z.extractfile('BUILD_CACHE.json'))
    anchors=meta['anchors']+[dict(path=parent.relative_to(ROOT).as_posix(),sha256=sha(parent))];baseline={}
    for r in anchors:
        f=ROOT/r['path'];assert sha(f)==r['sha256']
        with tarfile.open(f)as z:m=json.load(z.extractfile('BUILD_CACHE.json'))
        for row in m['files']:baseline[('build/collection_windows/'if f.name=='collection_windows_aot.tar.xz'else'')+row['path']]=row['sha256']
    files=[]
    for folder in ['collection_windows','collection_review_native']:
        for f in sorted((ROOT/'build'/folder).glob('*')):
            allowed=f.suffix in{'.o','.d','.sha256','.json'}or f.name=='AlphaAnthology.exe'
            if f.is_file()and allowed and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f):files.append(f)
    work=ROOT/'build/gold153';cold=work/'final-cold'
    for case,count in [('attract',5400),('results',12000),('two',1800),('original',1800)]:
        rows=[s.split()for s in(cold/(case+'-before')/'trace.txt').read_text().splitlines()]
        for suffix in ['before','final']:
            folder=cold/(case+'-'+suffix);files.append(folder/'trace.txt');files.append(work/f'{case}-{suffix}.log')
            for n in range(0,count,60):
                files.append(folder/f'{n}-original.ppm')
                if(case!='original'and rows[n][5]=='224')or n in[420,540,780,840,960,1080,1200,1380,1440,1500,1560,2640,5760,6360,7440]:files.append(folder/f'{n}-wide.ppm')
    for name in ['Before_Test_Source.cpp','Production_Before.cpp','before-capture.build.json','windows-build.log','current-native-build.log','verification.log']:files.append(work/name)
    row=write_cache(archive.name,list(dict.fromkeys(files)),dict(anchors=anchors,platform='Windows x64 candidate and private native comparison inputs',private_native_executables='Rebuild/relink from saved content-bound object layers; no private non-Windows player delivery',windows_runtime_execution=False),checkpoint=a.checkpoint)
    record.write_text(json.dumps(dict(source_checkpoint=a.checkpoint,shipping=False,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2))
if __name__=='__main__':main()
