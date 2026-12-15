#!/usr/bin/env python3
"""Retain original wide/action fetch evidence and non-resumable residency proofs."""
import hashlib
import io
import json
from pathlib import Path
import tarfile

ROOT=Path(__file__).resolve().parents[1]
TRIALS=Path('/tmp/alpha-saturn-roster')


def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    paths=[]
    for trace in sorted(TRIALS.glob('*.code.trace')):
        if trace.name.startswith(('oracle-wide-','wall-ref-','actions-ref-')):
            prefix=str(trace)[:-len('.code.trace')]
            for suffix in ('.code.trace','.windows.bin','.sound.trace'):
                path=Path(prefix+suffix);paths.append((path,'traces/'+path.name))
    for name in ('oracle-wide-21-dhalsim.high.bin','wall-native-chunli-corner.high.bin'):
        path=TRIALS/name;paths.append((path,'residency/'+name))
    if len(paths)!=74:raise ValueError('Expected 24 complete original trace triplets and two residency proofs')
    rows=[dict(member=member,bytes=path.stat().st_size,sha256=sha(path)) for path,member in paths]
    manifest=dict(files=rows,purpose='Original actual-fetch evidence and high-WRAM code-prefix identities; not resumable save states')
    target=ROOT/'cache/oracle/saturn/wide_character_reference_trials.tar.xz';pending=target.with_suffix('.pending')
    with tarfile.open(pending,'w:xz',preset=6) as archive:
        content=(json.dumps(manifest,indent=2)+'\n').encode();entry=tarfile.TarInfo('SOURCE_FILES.json');entry.size=len(content)
        archive.addfile(entry,io.BytesIO(content))
        for path,member in paths:archive.add(path,arcname=member,recursive=False)
    with tarfile.open(pending,'r:xz') as archive:
        if len(archive.getmembers())!=len(rows)+1:raise ValueError('Wrong original-evidence archive member count')
        for row in rows:
            data=archive.extractfile(row['member']).read()
            if len(data)!=row['bytes'] or hashlib.sha256(data).hexdigest()!=row['sha256']:
                raise ValueError('Original-evidence archive payload differs')
    pending.replace(target)
    report=dict(path=str(target.relative_to(ROOT)),bytes=target.stat().st_size,sha256=sha(target),
                files=len(rows),original_bytes=sum(row['bytes'] for row in rows),all_payloads_verified=True,
                resumable_states=False,actual_trace_triplets=24)
    (ROOT/'evidence/saturn_wide_reference_archive.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
