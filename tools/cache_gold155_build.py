"""Preserve current Gold candidates and objects whose source changed since154."""
import json,zipfile
from pathlib import Path
from cache_naomi121_build import ROOT,sha,write_cache
from build_cache_guard import verify_link

def main():
    parent=ROOT.parent/'recovery/Alpha_Anthology_Source_Cache_154_Working.zip'
    assert sha(parent)=='b5faf88dd1e291fbc83a81981cab5461efe06ce627a5b9f6ab35b7634cc42c45'
    with zipfile.ZipFile(parent)as z:
        old={r['path']:r['sha256']for r in json.loads(z.read('Alpha_Anthology/CHECKPOINT_MANIFEST.json'))}
    archive=ROOT/'cache/build/gold155_build.tar.xz';assert not archive.exists()
    files=set();changed=[];linked_sources={}
    for folder,source in [('upper','ro5'),('gold','ro6'),('hyper','ro9'),('alpha','alpha'),('alpha2','alpha2'),('zero2alpha','zero2alpha'),('gemfighter','gemfighter')]:
        for sound in [False,True]:
            stem=folder+('_sound'if sound else'');base=source+('_sound'if sound else'')
            manifest=ROOT/'cache/aot'/(stem+'_linked')/'symbol_manifest.json'
            if not manifest.is_file():continue
            for row in json.loads(manifest.read_text()):
                original=f'cache/aot/{base}/{row["file"]}'
                linked_sources[(manifest.parent/row['file']).resolve()]=(row['linked_sha256'],old.get(original),row['source_sha256'])
    for target in ['build/collection_windows/AlphaAnthology.exe','build/collection_review_native/AlphaAnthology','build/collection_review_native/gold_forms155']:
        exe=ROOT/target;receipt=verify_link(exe);files.add(exe.with_suffix('.build.json'))
        if exe.suffix=='.exe':files.add(exe)
        for r in receipt['inputs']:
            obj=Path(r['path']).resolve()
            if obj.suffix!='.o' or not obj.is_relative_to(ROOT/'build'):continue
            meta=json.loads(obj.with_suffix('.build.json').read_text())
            def revised(dep):
                p=Path(dep['path']).resolve()
                if p in linked_sources:
                    linked,previous,original=linked_sources[p]
                    assert linked==dep['sha256'],'Linked object source differs from its exact transform receipt'
                    return previous!=original
                return p.is_relative_to(ROOT) and p.parts[len(ROOT.parts)]!='build' and old.get(p.relative_to(ROOT).as_posix())!=dep['sha256']
            if not any(revised(d)for d in meta['inputs']):continue
            changed.append(obj.relative_to(ROOT).as_posix());files.add(obj);files.add(obj.with_suffix('.build.json'))
            for suffix in ['.d','.sha256']:
                if obj.with_suffix(suffix).is_file():files.add(obj.with_suffix(suffix))
    for folder in ['forms-vs','frontend-final']:
        files.update(f for f in(ROOT/'build/gold155'/folder).rglob('*')if f.is_file())
    files.update(ROOT/'build/gold155'/s for s in ['forms-vs-run.log','frontend-stage-a-final.log','frontend-stage-b-final.log','frontend-build-current.log','windows-build.log'])
    files.add(ROOT/'build/gold155/Private_Runner_Compaction.json');files.add(ROOT/'build/gold155/Reference_Runner_Compaction.json')
    row=write_cache(archive.name,sorted(files),dict(required_parent_source_sha256=sha(parent),parent_warm_cache='cache/build/gold154_build.tar.xz',changed_objects=sorted(set(changed)),
        private_executables_omitted=True,restore_payload_paths_relative_to_project=True,windows_runtime=False),checkpoint=155)
    (ROOT/'reference/gold155_build_cache.json').write_text(json.dumps(dict(source_checkpoint=155,shipping=False,archive=row),indent=2)+'\n')
    print(json.dumps(row,indent=2))

if __name__=='__main__':main()
