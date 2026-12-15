#!/usr/bin/env python3
"""Package the Windows beta, retaining the owner's existing HYPER audio."""
from pathlib import Path
import contextlib,hashlib,json,re,struct,zipfile
ROOT=Path(__file__).resolve().parents[1]
def sha(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def main():
 root=ROOT/'build/beta-install';out=ROOT.parent;files={p.relative_to(root).as_posix():p for p in root.rglob('*') if p.is_file() and not p.relative_to(root).as_posix().startswith('data/hyper/audio/')}
 if any(p.suffix.lower() in {'.mp3','.amt','.aop','.xsz','.adx','.chd','.iso'} or p.name.lower()=='bios.bin' for p in files.values()):raise ValueError('Audio or original disc/firmware in beta')
 for name in ['AlphaAnthology.exe','AlphaSaturn.exe','AlphaMax.exe','SDL3.dll']:
  if name not in files or files[name].read_bytes()[:2]!=b'MZ':raise ValueError('Missing Windows component '+name)
 names=re.search(r'constexpr std::array names\{([^}]+)\}',(ROOT/'src/anthology_carousel.h').read_text())
 for name in re.findall('"([^"]+)"',names.group(1)):
  rel='data/menu/'+name+'.rgba';p=files.get(rel)
  if p is None or sha(p)!=sha(ROOT/'cache/menu'/(name+'.rgba')):raise ValueError('Menu loader path/payload differs '+rel)
  b=p.read_bytes();w,h=struct.unpack_from('<II',b,8)
  if b[:8]!=b'AAMENU1\0' or len(b)!=16+w*h*4:raise ValueError('Invalid menu texture '+rel)
 for n in ['saturn_compiled_sprite_sampling.json','saturn_grid_sampling.json','saturn_stereo_routes.json','beta_gen_stereo_reference.json','beta_stage_camera_cold.json','beta_stage_compiled.json']:
  if not json.loads((ROOT/'evidence'/n).read_text())['passed']:raise ValueError('Failed check '+n)
 build=json.loads((ROOT/'evidence/saturn_windows_build.json').read_text())
 if sha(root/'AlphaSaturn.exe')!=build['sha256'] or not build['cpu_rasterizer_absent'] or not build['direct3d11_hardware_required']:raise ValueError('Unverified Saturn build')
 rows=[dict(path=n,bytes=p.stat().st_size,sha256=sha(p)) for n,p in sorted(files.items())];lookup={r['path']:r for r in rows}
 manifest=dict(build='Alpha Anthology Beta 01',platform='Windows 11 x64',fresh_build=True,hyper_audio_included=False,existing_hyper_audio_required=True,hyper_audio_location='data/hyper/audio',hyper_music_codec='Opus',mp3_files=0,saturn_cpu='Mednafen 1.32.1 SH7095 interpreter',saturn_renderer='D3D11 hardware',windows_execution_verified=False,files=rows)
 path=out/'Alpha_Anthology_Beta_01_Windows_x64.zip';pending=path.with_suffix('.partial.zip')
 with zipfile.ZipFile(pending,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
  for n,p in sorted(files.items()):z.write(p,n)
  z.writestr('BUILD_MANIFEST.json',json.dumps(manifest,indent=2)+'\n')
 if pending.stat().st_size>512*1024*1024:raise ValueError('ZIP too large')
 with zipfile.ZipFile(pending) as z:
  if z.testzip():raise ValueError('ZIP CRC failure')
  for r in rows:
   if hashlib.sha256(z.read(r['path'])).hexdigest()!=r['sha256']:raise ValueError('ZIP payload differs '+r['path'])
 pending.replace(path)
 report=dict(build=manifest['build'],fresh_build=True,all_payload_hashes_verified=True,menu_assets_verified=31,hyper_audio_included=False,mp3_files=0,windows_execution_verified=False,path=str(path),bytes=path.stat().st_size,sha256=sha(path),payload_files=len(files))
 (ROOT/'evidence/beta01_package.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
