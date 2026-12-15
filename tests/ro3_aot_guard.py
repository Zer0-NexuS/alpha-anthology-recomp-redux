"""The incomplete original dispatch must fail the maintained mandatory-target guard."""
import hashlib,json,sys,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'tools'))
from generate_ro3_native import check_targets
from prepare_ro3_program import verified_callbacks
targets=verified_callbacks((ROOT/'cache/anthology/recovered_ro3/program.bin').read_bytes())
with zipfile.ZipFile(ROOT.parent/'recovery/Alpha_Anthology_Master_Source.zip')as z:
 old=z.read('Alpha_Anthology/cache/aot/ro3/native_table.cpp').decode()
current=(ROOT/'cache/aot/ro3/native_table.cpp').read_text()
check_targets(current,targets)
try:check_targets(old,targets)
except AssertionError as e:reason=str(e)
else:raise AssertionError('Original incomplete dispatch passed')
row=dict(current_passes=True,incomplete_master_dispatch_rejected=True,rejection=reason,mandatory_family_entries=len(targets),original_table_sha256=hashlib.sha256(old.encode()).hexdigest(),current_table_sha256=hashlib.sha256(current.encode()).hexdigest())
(ROOT/'evidence/alpha3_reference144/old-dispatch-negative-control.json').write_text(json.dumps(row,indent=2)+'\n');print(json.dumps(row,indent=2))
