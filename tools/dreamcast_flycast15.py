#!/usr/bin/env python3
"""Private original Dreamcast Flycast observer. Never a shipped backend."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import secrets
import selectors
import socket
import struct
import subprocess
import sys
import time
import zipfile

ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--runtime',type=Path,default=Path('/tmp/alpha-dreamcast-flycast'))
    p.add_argument('--x11-runtime',type=Path,default=Path('/tmp/alpha-ps2-oracle'))
    p.add_argument('--game',type=Path,default=ROOT.parent/'upload/dreamcast-usa/extracted/Street Fighter Alpha 3 (USA).chd')
    p.add_argument('--display',type=int,default=94)
    p.add_argument('--output',type=Path,help='Private observation output directory')
    p.add_argument('--emulator',type=Path,help='Explicit private reference executable; skips AppImage preparation')
    p.add_argument('--interpreter',action='store_true',help='Use original SH4 interpreter for instruction tracing')
    p.add_argument('--handoff-output',type=Path,help='Enable the private read-only pre-entry capture hook')
    p.add_argument('--audio-samples',type=int,help='After entry capture, freeze SH4 and step only original AICA for this many samples')
    a=p.parse_args();work=a.runtime.resolve();x11=a.x11_runtime.resolve()
    if not(x11/'sysroot/usr/bin/Xvfb').exists():
        subprocess.run([sys.executable,ROOT/'tools/prepare_reference_x11.py'],check=True)
    if a.audio_samples is not None and (not a.handoff_output or not 1<=a.audio_samples<=100000):
        p.error('--audio-samples requires --handoff-output and 1..100000 samples')
    if a.emulator:
        if not a.emulator.is_file():raise ValueError('Explicit reference executable is missing')
    else:
        subprocess.run([sys.executable,ROOT/'tools/prepare_naomi_oracle.py'],check=True)
    with a.game.open('rb') as source:game_hash=hashlib.file_digest(source,'sha256').hexdigest()
    if game_hash not in {'1680185284880cd20a2d17d7294b62e15413965257f401bed82923106c671971','d60f16f10df8b32da04b7c7bcc2e4a4a7b8e24dea7a1918f892b7c4748fa19ac'}:
        raise ValueError('Original game image differs')
    cfg=work/'config/flycast';data=work/'data/flycast';out=a.output.resolve() if a.output else work/'reference';run=work/'run'
    for d in [cfg,data,out,run]:d.mkdir(parents=True,exist_ok=True)
    (cfg/'flycast.lua').write_bytes((ROOT/'tools/dreamcast_flycast15.lua').read_bytes())
    (cfg/'emu.cfg').write_text('[config]\nDreamcast.Region = 1\nDreamcast.Language = 1\nUseReios = yes\nDreamcast.AutoLoadState = no\nDreamcast.AutoSaveState = no\nDynarec.Enabled = '+('no' if a.interpreter else 'yes')+'\nDebug.GDBEnabled = yes\nDebug.GDBPort = 3263\nDebug.GDBWaitForConnection = no\nrend.vsync = no\nrend.Resolution = 480\nrend.Fullscreen = no\nFetchBoxart = no\nLuaFileName = flycast.lua\n\n[audio]\nbackend = null\n')
    auth=work/'xauthority';cookie=struct.pack('>HH',65535,0)
    for item in [str(a.display).encode(),b'MIT-MAGIC-COOKIE-1',secrets.token_bytes(16)]:cookie+=struct.pack('>H',len(item))+item
    auth.write_bytes(cookie);auth.chmod(0o600)
    env=dict(os.environ,DISPLAY=f'127.0.0.1:{a.display}.0',XAUTHORITY=str(auth),
        XDG_CONFIG_HOME=str(work/'config'),XDG_DATA_HOME=str(work/'data'),XDG_RUNTIME_DIR=str(run),
        XKB_BINDIR=str(x11/'sysroot/usr/bin'),LIBGL_ALWAYS_SOFTWARE='1',ALPHA_NAOMI_ORACLE_OUTPUT=str(out),
        LD_LIBRARY_PATH=str(x11/'sysroot/usr/lib/x86_64-linux-gnu')+':'+str(Path('/tmp/alpha-naomi-oracle/squashfs-root/usr/lib')))
    env.pop('WAYLAND_DISPLAY',None)
    if a.handoff_output:
        handoff=a.handoff_output.resolve();handoff.mkdir(parents=True,exist_ok=True)
        env['ALPHA_NAOMI_HANDOFF_OUTPUT']=str(handoff)
    if a.audio_samples:
        env['ALPHA_NAOMI_AUDIO_SAMPLES']=str(a.audio_samples)
    xvfb=subprocess.Popen([str(x11/'sysroot/usr/bin/Xvfb'),f':{a.display}','-screen','0','1280x960x24',
        '-auth',str(auth),'-nolisten','unix','-nolisten','local','-listen','tcp','-noreset',
        '-xkbdir',str(x11/'sysroot/usr/share/X11/xkb')],env=env,stdout=(work/'xvfb.log').open('w'),stderr=subprocess.STDOUT)
    emulator=None
    try:
        deadline=time.monotonic()+10
        while True:
            if xvfb.poll() is not None:raise RuntimeError('Private X server failed')
            try:
                with socket.create_connection(('127.0.0.1',6000+a.display),timeout=.2):break
            except OSError:
                if time.monotonic()>deadline:raise RuntimeError('Private X server did not start')
                time.sleep(.1)
        executable=a.emulator.resolve() if a.emulator else Path('/tmp/alpha-naomi-oracle/squashfs-root/usr/bin/flycast')
        emulator=subprocess.Popen([str(executable),str(a.game.resolve())],
            env=env,cwd=work,stdout=(work/'flycast.log').open('w'),stderr=subprocess.STDOUT)
        print(json.dumps(dict(started_pid=emulator.pid,display=env['DISPLAY'])),flush=True)
        selector=selectors.DefaultSelector();selector.register(sys.stdin,selectors.EVENT_READ)
        while emulator.poll() is None:
            for key,_ in selector.select(.5):
                line=key.fileobj.readline()
                if not line:return
                cmd=json.loads(line);op=cmd['op']
                if op=='quit':return
                if op=='status':
                    print(json.dumps(dict(pid=emulator.pid,running=emulator.poll() is None,
                        snapshots=[p.name for p in out.glob('*.bin')],log_tail=(work/'flycast.log').read_text(errors='replace')[-2500:])),flush=True)
                elif op=='key':
                    key=cmd['key']
                    if key not in ('Return','x','c','s','d','f','v','Up','Down','Left','Right'):
                        raise ValueError('Use original player controls only')
                    seconds=float(cmd.get('seconds',.15))
                    if not .02<=seconds<=.5:raise ValueError('Key duration must be .02..0.5 seconds')
                    def xdo(*arguments):
                        return subprocess.check_output([str(x11/'sysroot/usr/bin/xdotool'),
                            *map(str,arguments)],env=env,text=True).strip()
                    windows=xdo('search','--onlyvisible','--pid',emulator.pid).splitlines()
                    if not windows:raise RuntimeError('Original emulator render window is missing')
                    xdo('windowfocus','--sync',windows[-1])
                    xdo('keydown',key)
                    try:time.sleep(seconds)
                    finally:xdo('keyup',key)
                    result=dict(key=key,seconds=seconds,method='Original SDL keyboard path via private XTest',time=time.monotonic())
                    with (out/'controller_inputs.jsonl').open('a') as file:file.write(json.dumps(result)+'\n')
                    print(json.dumps(result),flush=True)
                elif op=='button':
                    bits=int(cmd['bits']);frames=int(cmd.get('frames',8))
                    if not 0<bits<65536 or not 1<=frames<=60:raise ValueError('Invalid original pad event')
                    (out/'button-request').write_text(f'{bits} {frames}')
                    print(json.dumps(dict(original_pad_buttons=bits,frames=frames)),flush=True)
                elif op=='dump':
                    label=cmd['label'];base=int(cmd.get('base',0x0c000000));length=int(cmd.get('length',16*1024*1024))
                    if not label.replace('_','').isalnum()or base%4 or length%4 or not 4<=length<=16*1024*1024:raise ValueError('Invalid read-only snapshot')
                    (out/'dump-request').write_text(f'{label} {base} {length}')
                    print(json.dumps(dict(snapshot_requested=label,base=base,bytes=length)),flush=True)
                elif op=='screenshot':
                    from PIL import ImageGrab
                    destination=out/'screen.png'
                    previous=os.environ.get('XAUTHORITY')
                    os.environ['XAUTHORITY']=str(auth)
                    try:ImageGrab.grab(xdisplay=env['DISPLAY']).save(destination)
                    finally:
                        if previous is None:os.environ.pop('XAUTHORITY',None)
                        else:os.environ['XAUTHORITY']=previous
                    print(json.dumps(dict(screenshot=str(destination))),flush=True)
                else:raise ValueError('Unknown command')
        print(json.dumps(dict(emulator_exit=emulator.returncode,log=str(work/'flycast.log'))),flush=True)
    finally:
        for proc in [emulator,xvfb]:
            if proc is not None and proc.poll() is None:
                proc.terminate()
                try:proc.wait(timeout=5)
                except subprocess.TimeoutExpired:proc.kill();proc.wait()

if __name__=='__main__':main()
