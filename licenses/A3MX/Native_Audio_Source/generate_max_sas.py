#!/usr/bin/env python3
"""Adapt the supplied SAS voice mixer to MAX's native firmware ABI."""
from pathlib import Path
import hashlib,json,re
ROOT=Path(__file__).resolve().parents[1]
PINS={
 'hle_sas.c':'2da57c8734514cecb5ba82320b4c17fefabd3bb87c85f429ec3a3f4edacbb5ca',
 'sas_reverb.c':'3929cc1f7168f9ab5be51f56f13770a5e4cdef56ca782c247d8617bcf162c061',
}
NIDS={
 'Init':0x42778A9F,'SetVoice':0x99944089,'SetPitch':0xAD84D37F,
 'SetVolume':0x440CA7D8,'SetADSR':0x019B25EB,'SetADSRmode':0x9EC3676A,
 'SetSimpleADSR':0xCBCD4F79,'SetSL':0x5F9529F6,'SetKeyOn':0x76F01ACA,
 'SetKeyOff':0xA0CF2FA4,'Core':0xA3589D81,'CoreWithMix':0x50A14DFC,
 'GetEndFlag':0x68A46B95,'SetPause':0x787D04D5,'GetPauseFlag':0x2C8E6AB3,
 'GetEnvelopeHeight':0x74AE582A,'SetNoise':0xB7660A23,'RevType':0x33D4AB37,
 'RevParam':0x267A6DD2,'RevEVOL':0xD5A229C9,'RevVON':0xF983B186,
}
def generate(output):
 output.mkdir(parents=True,exist_ok=True);sources=[]
 for name,want in PINS.items():
  source=ROOT/'third_party/a3mx_reference/src/platform'/name
  data=source.read_bytes()
  if hashlib.sha256(data).hexdigest()!=want:raise ValueError('SAS reference changed: '+name)
  text=data.decode().replace('#include "rt.h"','#include "max_sas_adapter.h"')
  if name=='hle_sas.c':
   # Reference globals are private to the MAX adapter, not the shared SDK.
   text += '\nstatic uint64_t frames_rendered, samples_nonzero;\n'
   text += 'uint64_t alpha_max_sas_frames(void){return frames_rendered;}\nuint64_t alpha_max_sas_nonzero(void){return samples_nonzero;}\n'
   for entry in NIDS:
    text+='static void max_sas_'+entry+'(void){\n'
    if entry in ('Core','CoreWithMix'):
     text+='if(!psp_mem_ptr(psp_arg(1),(uint32_t)grain*(output_mode?8u:4u))){psp_ret(0x800200D3u);return;}\n'
    if entry=='SetVoice':
     text+='if(!psp_mem_ptr(psp_arg(2),psp_arg(3))){psp_ret(0x800200D3u);return;}\n'
    text+='hle___sceSas'+entry+'(&psp_cpu);\n'
    if entry in ('Core','CoreWithMix'):
     text+='++frames_rendered;const int16_t *p=psp_mem_ptr(psp_arg(1),(uint32_t)grain*(output_mode?8u:4u));for(int i=0;i<grain;++i)samples_nonzero+=(p[i*2]!=0||p[i*2+1]!=0);\n'
    text+='}\n'
   text+='void alpha_max_sas_register(void){\nframes_rendered=samples_nonzero=0;\n'
   for entry,nid in NIDS.items():text+=f'psp_hle_register(0x{nid:08X}u,"sceSasCore","__sceSas{entry}",max_sas_{entry});\n'
   text+='}\n'
  path=output/('max_'+name)
  if not path.exists()or path.read_text()!=text:path.write_text(text)
  sources.append(path)
 return sources
if __name__=='__main__':
 print(json.dumps([str(p)for p in generate(ROOT/'cache/max/native_audio')],indent=2))
