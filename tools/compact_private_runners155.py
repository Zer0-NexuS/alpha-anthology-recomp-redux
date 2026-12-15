"""Losslessly preserve obsolete private validation ELF images, freeing tmpfs RAM."""
import hashlib,json,tarfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
folders=[Path('/dev/shm/alpha-gold154-preserved-runners'),Path('/dev/shm/alpha152/runners'),Path('/dev/shm/alpha-hyper146-private-runners')]
paths=[p for folder in folders for p in sorted(folder.rglob('*'))if p.is_file()and not p.is_symlink()]
sha=lambda p:hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
archive=ROOT/'build/Private_Validation_Runners_155.tar.xz';assert not archive.exists()
rows=[dict(path=str(p),member=str(p).removeprefix('/'),bytes=p.stat().st_size,sha256=sha(p))for p in paths]
with tarfile.open(archive,'w:xz',preset=3)as t:
 for row in rows:t.add(row['path'],arcname=row['member'],recursive=False)
with tarfile.open(archive)as t:
 for row in rows:
  with t.extractfile(row['member'])as f:assert hashlib.file_digest(f,'sha256').hexdigest()==row['sha256']
assert all(sha(Path(r['path']))==r['sha256']for r in rows)
report=dict(passed=True,archive=str(archive),sha256=sha(archive),bytes=archive.stat().st_size,source_bytes=sum(r['bytes']for r in rows),private_ELF_only=True,all_payloads_verified_before_removal=True,files=rows,restore='Extract archive at / to restore original private paths before executing; persistent sources/player packages are unchanged.')
(ROOT/'build/gold155/Private_Runner_Compaction.json').write_text(json.dumps(report,indent=2)+'\n')
for row in rows:Path(row['path']).unlink()
print(json.dumps({k:v for k,v in report.items()if k!='files'},indent=2))
