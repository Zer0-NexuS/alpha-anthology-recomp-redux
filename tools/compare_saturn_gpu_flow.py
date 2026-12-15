#!/usr/bin/env python3
"""Retain command-side mismatches explicitly; a completed replay is not acceptance."""
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 source=json.loads((ROOT/'evidence/saturn_software_stream.json').read_text());gpu=json.loads((ROOT/'evidence/saturn_gpu_stream.json').read_text())
 rows=[(ROOT/f'evidence/saturn_{kind}_flow.trace').read_text().splitlines() for kind in ['software','gpu']]
 phases=[];registers=[];control=[];players=[]
 for i,(a,b) in enumerate(zip(*rows)):
  a=a.split();b=b.split()
  if a[7:9]!=b[7:9]:phases.append(i+1)
  if a[9:25]!=b[9:25]:registers.append(i+1)
  if a[:3]+a[4:25]!=b[:3]+b[4:25]:control.append(i+1)
  if len(a)>25 and len(b)>25 and a[25]!=b[25]:players.append(i+1)
 result=dict(capture_completed=gpu['passed'],reference_equivalent=False,hardware_execution_verified=False,
  rows_software=len(rows[0]),rows_gpu=len(rows[1]),phase_differences=len(phases),master_register_differences=len(registers),
  first_master_register_difference_row=registers[0] if registers else None,first_cpu_control_difference_row=control[0] if control else None,
  player_object_differences=len(players),first_player_object_difference_row=players[0] if players else None,
  audio_equivalence_passed=source['audio_sha256']==gpu['audio_sha256'],
  state_hash_includes_software_framebuffers=True,
  scope='Original software reference and GPU command path finish the same replay; audio/control differences remain unaccepted. No GPU pixel execution or FPS is measured.')
 (ROOT/'evidence/saturn_gpu_reference_comparison.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
