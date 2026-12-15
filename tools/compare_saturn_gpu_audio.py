#!/usr/bin/env python3
"""Quantify the stereo difference without equating a hash mismatch with audibility."""
from pathlib import Path
import hashlib,json,math
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
paths=[ROOT/f'build/saturn_gpu_stream_{kind}/audio.s16le' for kind in ['software','gpu']]
arrays=[np.fromfile(p,dtype='<i2').reshape(-1,2) for p in paths]
if arrays[0].shape!=arrays[1].shape:raise SystemExit('Different audio lengths; cannot compare aligned streams')
a,b=[s.astype(np.float64) for s in arrays];different=np.any(a!=b,axis=1);indexes=np.flatnonzero(different);first=int(indexes[0]) if len(indexes) else None
rms=lambda data:float(np.sqrt(np.mean(data*data)))
error=rms(a-b);signal=rms(a);windows=[]
if first is not None:
 for start in range(first,len(a)-16640,5*44100):
  start=max(start,256);count=16384;lo=a[start:start+count];base=b[start:start+count];coarse=[]
  for lag in range(-128,129,8):coarse.append((rms(lo-b[start+lag:start+lag+count]),lag))
  _,lag=min(coarse);fine=[(rms(lo-b[start+delta:start+delta+count]),delta) for delta in range(max(-128,lag-7),min(128,lag+7)+1)];best,shift=min(fine)
  fa=np.abs(np.fft.rfft(lo,axis=0));fb=np.abs(np.fft.rfft(base,axis=0));norm=float(np.linalg.norm(fa)*np.linalg.norm(fb));similarity=float(np.sum(fa*fb)/norm) if norm else 1.0
  windows.append(dict(start_seconds=round(start/44100,6),frames=count,best_lag_samples=shift,best_lag_ms=round(shift/44.1,6),rms_difference=rms(lo-base),rms_after_single_shift=best,spectral_cosine_similarity=similarity))
report=dict(sample_rate=44100,channels=2,frames=len(a),seconds=len(a)/44100,input_sha256={kind:hashlib.sha256(path.read_bytes()).hexdigest() for kind,path in zip(['software','gpu'],paths)},differing_stereo_frames=int(np.sum(different)),first_difference_sample_frame=first,first_difference_seconds=first/44100 if first is not None else None,signal_rms=signal,difference_rms=error,signal_to_difference_db=20*math.log10(signal/error) if error else None,max_sample_difference=float(np.max(np.abs(a-b))),alignment_windows=windows,hardware_playback_verified=False,audible_equivalence_accepted=False,scope='Uncompressed native stereo captures. Numerical and lag measurements do not establish original-hardware timing or audible acceptance.')
(ROOT/'evidence/saturn_gpu_audio_comparison.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
