#!/usr/bin/env python3
"""Isolated RetroArch visual/input/save check on a private Xvfb display."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import secrets
import socket
import struct
import subprocess
import sys
import time

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--x11-runtime',type=Path,required=True)
    p.add_argument('--retroarch',type=Path,required=True)
    p.add_argument('--core',type=Path,required=True)
    p.add_argument('--content',type=Path,required=True)
    p.add_argument('--config',type=Path,required=True)
    p.add_argument('--shader',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True)
    p.add_argument('--display',type=int,default=197)
    p.add_argument('--max-frames',type=int,default=0)
    p.add_argument('--input-trace',type=Path)
    p.add_argument('--virtual-controller',type=Path)
    a=p.parse_args()
    if not 90<=a.display<=199:raise ValueError('Use a private validation display')
    work=a.work.resolve();work.mkdir(parents=True,exist_ok=True)
    runtime=a.x11_runtime.resolve();auth=work/'xauthority';cookie=struct.pack('>HH',65535,0)
    for b in [str(a.display).encode(),b'MIT-MAGIC-COOKIE-1',secrets.token_bytes(16)]:cookie+=struct.pack('>H',len(b))+b
    auth.write_bytes(cookie);auth.chmod(0o600)
    env=dict(os.environ,LD_LIBRARY_PATH=str(runtime/'sysroot/usr/lib/x86_64-linux-gnu'),XKB_BINDIR=str(runtime/'sysroot/usr/bin'),
        XAUTHORITY=str(auth),DISPLAY=f'127.0.0.1:{a.display}.0',XDG_CONFIG_HOME=str(work/'config'),XDG_DATA_HOME=str(work/'data'),
        XDG_RUNTIME_DIR=str(work/'run'),LIBGL_ALWAYS_SOFTWARE='1')
    Path(env['XDG_RUNTIME_DIR']).mkdir(exist_ok=True,mode=0o700)
    env.pop('WAYLAND_DISPLAY',None);env.pop('SDL_VIDEODRIVER',None)
    xvfb=subprocess.Popen([str(runtime/'sysroot/usr/bin/Xvfb'),f':{a.display}','-screen','0','1920x1080x24','-auth',str(auth),
        '-nolisten','unix','-nolisten','local','-listen','tcp','-noreset','-xkbdir',str(runtime/'sysroot/usr/share/X11/xkb')],env=env,
        stdout=(work/'xvfb.log').open('w'),stderr=subprocess.STDOUT)
    retroarch=None
    def xdo(*args):
        return subprocess.run([str(runtime/'sysroot/usr/bin/xdotool'),*map(str,args)],env=env,check=True,capture_output=True,text=True).stdout.strip()
    def windows():
        try:ids=xdo('search','--onlyvisible','--pid',retroarch.pid).split()
        except subprocess.CalledProcessError:ids=[]
        return [dict(id=int(i),name=xdo('getwindowname',i)) for i in ids]
    try:
        for _ in range(100):
            if xvfb.poll() is not None:raise RuntimeError('Private Xvfb failed')
            try:
                with socket.create_connection(('127.0.0.1',6000+a.display),timeout=.1):break
            except OSError:time.sleep(.1)
        else:raise TimeoutError('Xvfb did not become ready')
        qa=work/'qa.cfg';qa.write_text('audio_driver = "sdl2"\ninput_driver = "sdl2"\nvideo_gpu_screenshot = true\n')
        renv=dict(env,LD_LIBRARY_PATH=str(a.retroarch.resolve().parent.parent/'lib'),SDL_AUDIODRIVER='dummy')
        if a.input_trace:renv.update(LD_PRELOAD=str(a.input_trace.resolve()),ALPHA_X11_KEY_TRACE=str(work/'input-keymap.log'))
        controller=work/'controller.txt';controller.write_text('0 0\n')
        if a.virtual_controller:renv.update(LD_PRELOAD=str(a.virtual_controller.resolve())+':/lib/x86_64-linux-gnu/libSDL2-2.0.so.0',ALPHA_RETROARCH_CONTROLLER_FILE=str(controller))
        cmd=[str(a.retroarch.resolve()),'--verbose','--log-file',str(work/'retroarch.log'),'--config',str(a.config.resolve()),
            '--appendconfig',str(qa),'--set-shader',str(a.shader.resolve()),'--libretro',str(a.core.resolve())]
        if a.max_frames:cmd+=['--max-frames',str(a.max_frames)]
        cmd+=[str(a.content.resolve())]
        retroarch=subprocess.Popen(cmd,env=renv,stdout=(work/'console.log').open('w'),stderr=subprocess.STDOUT)
        manifest=dict(retroarch_sha256=hashlib.sha256(a.retroarch.read_bytes()).hexdigest(),core_sha256=hashlib.sha256(a.core.read_bytes()).hexdigest(),
            content_sha256=hashlib.sha256(a.content.read_bytes()).hexdigest(),config=str(a.config.resolve()),scope='Native Linux RetroArch visual validation, not Windows execution')
        (work/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
        print(json.dumps(dict(pid=retroarch.pid,display=env['DISPLAY'])),flush=True)
        for line in sys.stdin:
            try:
                c=json.loads(line);op=c['op']
                if op=='quit':
                    if retroarch.poll() is None:
                        rows=windows()
                        if rows:xdo('windowfocus','--sync',rows[-1]['id']);xdo('key','Escape')
                        try:retroarch.wait(timeout=10)
                        except subprocess.TimeoutExpired:retroarch.terminate();retroarch.wait(timeout=5)
                    print(json.dumps(dict(exit_code=retroarch.poll())),flush=True);break
                if op=='status':result=dict(process=retroarch.poll(),windows=windows())
                elif op=='key':
                    rows=windows();target=c.get('window',rows[-1]['id'] if rows else None)
                    if target is None:raise RuntimeError('No RetroArch window')
                    xdo('windowfocus','--sync',target);xdo('mousemove','--window',target,960,540);xdo('click',1)
                    xdo('keydown',c['key']);time.sleep(min(2.,float(c.get('seconds',.12))));xdo('keyup',c['key']);result=dict(window=target,focus=xdo('getwindowfocus'),key=c['key'])
                elif op=='screen':
                    from PIL import ImageGrab
                    name=Path(c['name']).name
                    if not name.endswith('.png'):raise ValueError('Use PNG')
                    os.environ['XAUTHORITY']=str(auth);target=work/name;ImageGrab.grab(xdisplay=env['DISPLAY']).save(target);result=dict(path=str(target))
                elif op=='pad':
                    if not a.virtual_controller:raise ValueError('No validation controller attached')
                    buttons=int(c.get('buttons',0));hat=int(c.get('hat',0))
                    if buttons&~0x7fff or hat&~15:raise ValueError('Invalid controller state')
                    controller.write_text(f'{buttons:x} {hat:x}\n');time.sleep(min(2.,float(c.get('seconds',.15))));controller.write_text('0 0\n');result=dict(buttons=buttons,hat=hat)
                else:raise ValueError('Unknown operation')
                print(json.dumps(result),flush=True)
            except Exception as e:print(json.dumps(dict(error=str(e))),flush=True)
    finally:
        if retroarch and retroarch.poll() is None:retroarch.terminate();retroarch.wait(timeout=5)
        xvfb.terminate();xvfb.wait(timeout=5)

if __name__=='__main__':main()
