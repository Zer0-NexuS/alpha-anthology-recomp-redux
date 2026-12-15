"""Preserve Alpha's checked build/evidence above immutable137 anchors."""
import argparse, hashlib, json, tarfile
from pathlib import Path
from cache_naomi121_build import ROOT, sha, write_cache
from cache_beta134_build import metadata

def main():
    p=argparse.ArgumentParser();p.add_argument('action',choices=['save','restore']);a=p.parse_args()
    record=ROOT/'reference/alpha_gold138_build_cache.json';archive=ROOT/'cache/build/alpha_gold138_build.tar.xz'
    if a.action=='save':
        assert not archive.exists() and not record.exists()
        from build_cache_guard import verify_link
        for target in ['collection_windows/AlphaAnthology.exe','alpha_gold_native/alpha_gold_review']:
            verify_link(ROOT/'build'/target)
        parent=ROOT/'cache/build/alpha_gold137_build.tar.xz'
        anchors=metadata(parent)['anchors']+[dict(path=parent.relative_to(ROOT).as_posix(),sha256=sha(parent))]
        baseline={}
        for row in anchors:
            f=ROOT/row['path'];assert sha(f)==row['sha256']
            for old in metadata(f)['files']:
                baseline[('build/collection_windows/' if f.name=='collection_windows_aot.tar.xz' else '')+old['path']]=old['sha256']
        files=[]
        for folder in ['collection_windows','alpha_gold_native']:
            for f in sorted((ROOT/'build'/folder).glob('*')):
                if f.is_file() and (f.suffix in {'.o','.d','.sha256','.json','.exe'} or f.name=='alpha_gold_review') and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f):files.append(f)
        for folder in ['final','shadow-original']:
            files.extend(f for f in sorted((ROOT/'build/alpha_gold'/folder).rglob('*')) if f.is_file() and baseline.get(f.relative_to(ROOT).as_posix())!=sha(f))
        row=write_cache(archive.name,files,dict(anchors=anchors,platform='Windows x64 collection candidate and private native Alpha captures; not a release',content_bound_objects_and_link=True,windows_runtime_fps_claim=False),checkpoint=138)
        record.write_text(json.dumps(dict(source_checkpoint=138,shipping=False,archive=row),indent=2)+'\n');print(json.dumps(row,indent=2));return
    row=json.loads(record.read_text())['archive'];assert sha(archive)==row['sha256']
    with tarfile.open(archive) as t:
        m=json.load(t.extractfile('BUILD_CACHE.json'))
        for r in m['anchors']:assert sha(ROOT/r['path'])==r['sha256']
        for r in m['files']:
            rel=Path(r['path']);assert not rel.is_absolute() and '..' not in rel.parts
            b=t.extractfile(r['path']).read();assert len(b)==r['bytes'] and hashlib.sha256(b).hexdigest()==r['sha256']
            f=ROOT/rel;f.parent.mkdir(parents=True,exist_ok=True);f.write_bytes(b);f.chmod(r['mode'])
    print('Restored checked138 build/evidence. Maintained builders recheck current content.')

if __name__=='__main__':main()
