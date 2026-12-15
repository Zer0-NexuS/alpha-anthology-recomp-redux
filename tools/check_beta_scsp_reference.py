#!/usr/bin/env python3
"""Compare streamed Gen PCM voices with Mednafen's unmodified SCSP mixer."""
from pathlib import Path
import hashlib,json,struct,subprocess
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 work=ROOT/'build/mednafen_reference';pin=ROOT/'third_party/mednafen-1.32.1';native=ROOT/'third_party/SaturnRecomp/runner';ref=Path('/tmp/alpha-saturn-reference')
 flags=['-O2','-ffunction-sections','-fdata-sections']
 subprocess.run(['g++','-std=gnu++20',*flags,'-fsigned-char','-fwrapv','-DHAVE_CONFIG_H',*['-I'+str(p) for p in [work/'include',pin/'include',pin/'src/ss',work/'intl']],str(ROOT/'tests/saturn_mednafen_scsp.cpp'),'-Wl,--gc-sections','-o',str(work/'scsp-reference')],check=True)
 inc=['-I'+str(p) for p in [ref/'include',native/'include',native/'src']]
 obj=work/'scsp-interpolation.o';subprocess.run(['cc','-std=gnu11',*flags,*inc,'-c',str(native/'src/scsp.c'),'-o',str(obj)],check=True)
 subprocess.run(['cc','-std=gnu11',*flags,*inc,str(ROOT/'tests/saturn_native_scsp.c'),str(obj),str(ref/'scsp_dsp.o'),'-Wl,--gc-sections','-lm','-o',str(work/'scsp-native')],check=True)
 cases=[]
 for p in sorted((ROOT/'build/beta-gen-slots').glob('field-*.scsp')):
  if '.isolated.' in p.name:continue
  data=bytearray(p.read_bytes());regs=list(struct.unpack('<2048H',data[8:4104]))
  if not regs[14*16]&0x800:continue
  for i in range(32):
   if i not in (14,15):regs[i*16]&=~0x1800
  for a in range(0x700//2,2048):regs[a]=0
  regs[0x400//2]=15;data[8:4104]=struct.pack('<2048H',*regs);isolated=p.with_suffix('.isolated.scsp');isolated.write_bytes(data);outputs={};levels={}
  for name in ['reference','native']:
   out=p.with_suffix('.'+name+'.s16le');subprocess.run([str(work/('scsp-'+name)),str(isolated),str(out)],stdout=subprocess.DEVNULL,check=True);outputs[name]=out.read_bytes()
   samples=np.frombuffer(outputs[name],dtype='<i2').reshape(-1,2).astype(float);rms=np.sqrt(np.mean(samples*samples,axis=0));levels[name]=dict(rms=rms.tolist(),right_to_left_db=float(20*np.log10(rms[1]/rms[0])))
  cases.append(dict(field=int(p.stem[6:]),capture_sha256=sha(p),sample_frames=len(outputs['native'])//4,all_samples_equal=outputs['native']==outputs['reference'],output_sha256=hashlib.sha256(outputs['native']).hexdigest(),levels=levels))
 report=dict(passed=len(cases)==11 and all(c['all_samples_equal'] for c in cases),cases=cases,source_sha256=sha(native/'src/scsp.c'),reference_sha256=sha(pin/'src/ss/scsp.inc'),original_reference_logic_modified=False,physical_audio_verified=False,scope='Isolated static-slot replay from actual Gen intro/loop sound RAM and registers. Exact stereo sample comparison; no guest state resume, live streaming, or Windows device claim.')
 (ROOT/'evidence/beta_gen_stereo_reference.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(dict(passed=report['passed'],cases=len(cases),sample_frames=sum(c['sample_frames'] for c in cases))))
 raise SystemExit(0 if report['passed'] else 1)
if __name__=='__main__':main()
