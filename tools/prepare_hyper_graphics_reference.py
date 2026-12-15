"""Reconstruct genuine HYPER graphics/X tables for private graphics-only checks.

The protected Beta01 contains graphics, not the separately installed soundtrack.
This tool never fabricates a music stream or changes production audio code.
"""
import argparse,hashlib,json,zipfile
from pathlib import Path
from verified_module import load_module
ROOT=Path(__file__).resolve().parents[1]
def main():
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--base',type=Path,default=ROOT.parent/'recovery/base_runtime/Alpha_Anthology_Beta_01_Windows_x64.zip');args=parser.parse_args();base=args.base.resolve()
 with base.open('rb')as f:assert hashlib.file_digest(f,'sha256').hexdigest()=='50ccff63b38f9139b3320022f51c2bf6795500170d3c813ba355848519cf5dde'
 output=ROOT/'build/runtime/hyper';assert not output.exists();rows=[]
 with zipfile.ZipFile(base)as z:
  for name in z.namelist():
   if not name.startswith('data/hyper/')or name.endswith('/'):continue
   p=output/name.removeprefix('data/hyper/');p.parent.mkdir(parents=True,exist_ok=True);b=z.read(name);p.write_bytes(b);rows.append(dict(path=p.relative_to(ROOT).as_posix(),source_member=name,bytes=len(b),sha256=hashlib.sha256(b).hexdigest()))
 assert hashlib.sha256((output/'program.bin').read_bytes()).hexdigest()=='e1a91fadc8214068c938e92673e1c74966fe0fc51bf6d1324535baeeb6bf22d9'
 audio=output/'audio';audio.mkdir();records={r['index']:r for r in json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())};reference=json.loads((ROOT/'third_party/hyper_checkpoint_reference/analysis/audio/hyper_audio_manifest.json').read_text());_,module=load_module(544)
 assert hashlib.sha256(module).hexdigest()==records[544]['decoded_sha256']
 table=module[0x5cb300-0x1f0000:0x5d4300-0x1f0000];assert len(table)==4608*8
 assert all(table[r['command']*8:r['command']*8+8].hex()==r['record']for r in reference['commands'])
 (audio/'commands.bin').write_bytes(table);(audio/'shouts.bin').write_bytes(module[0x5d4380-0x1f0000:0x5d43c8-0x1f0000]);assert(audio/'shouts.bin').stat().st_size==72
 (audio/'streams.json').write_text(json.dumps(reference['streams'],indent=2)+'\n')
 with(ROOT/'cache/anthology/X_DATA.BIN').open('rb')as f:
  for i in range(313,347):
   r=records[i];f.seek(r['offset']);b=f.read(r['size']);assert len(b)==r['size']and hashlib.sha256(b).hexdigest()==r['sha256'];(audio/f'X_{i:04d}.raw').write_bytes(b)
 for p in sorted(audio.iterdir()):
  b=p.read_bytes();rows.append(dict(path=p.relative_to(ROOT).as_posix(),bytes=len(b),sha256=hashlib.sha256(b).hexdigest(),retained_original_X_or_table=True))
 record=dict(game='hyper',original_program_sha256='e1a91fadc8214068c938e92673e1c74966fe0fc51bf6d1324535baeeb6bf22d9',original_base_library_file_id='private backup reference',files=rows,graphics_only_diagnostic=True,music_not_fabricated=True,production_audio_code_unchanged=True)
 (ROOT/'build/hyper-146-runtime-provenance.json').write_text(json.dumps(record,indent=2)+'\n');print('Original HYPER data and34 exact X banks prepared for private graphics-only checks')
if __name__=='__main__':main()
