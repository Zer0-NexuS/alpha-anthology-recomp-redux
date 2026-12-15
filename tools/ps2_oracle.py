#!/usr/bin/env python3
"""Isolated original-disc PCSX2 reference with PINE and real keys.

The private runtime contains the verified official PCSX2 AppImage extraction
and private Debian Xvfb/xdotool dependencies. This tool never uses an existing
PCSX2 configuration, memory card or save. JSON commands arrive on stdin.
"""
import argparse
import configparser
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

ROOT=Path(__file__).resolve().parents[1]

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--runtime',type=Path,required=True)
    ap.add_argument('--bios',type=Path,required=True)
    ap.add_argument('--disc',type=Path,required=True)
    ap.add_argument('--display',type=int,default=98)
    ap.add_argument('--renderer',type=int,default=13)
    ap.add_argument('--debugger',action='store_true')
    ap.add_argument('--state',type=Path,help='Resume an immutable original-emulator reference state')
    ap.add_argument('--allow-zero2alpha-route',action='store_true',
        help='Permit one checked resident-menu mapping byte for the absent USA ro4 card')
    ap.add_argument('--allow-hyper-route',action='store_true',
        help='Permit one checked resident-menu mapping byte to reach original ro9 without unlock grinding')
    a=ap.parse_args();work=a.runtime.resolve()
    if a.allow_zero2alpha_route and a.allow_hyper_route:
        raise ValueError('Use only one diagnostic card route per oracle run')
    if not 90<=a.display<=199:raise ValueError('Use a dedicated oracle display')
    binary=work/'squashfs-root/usr/bin/pcsx2-qt'
    settings=work/'data/PCSX2/inis/PCSX2.ini'
    cfg=configparser.ConfigParser(interpolation=None);cfg.optionxform=str
    if not cfg.read(settings):raise ValueError('Initialize this private runtime with -testconfig first')
    def setting(section,key,value):
        if not cfg.has_section(section):cfg.add_section(section)
        cfg.set(section,key,str(value))
    for section,key,value in [('UI','SetupWizardIncomplete','false'),('UI','ConfirmShutdown','false'),
        ('EmuCore','EnablePINE','true'),('EmuCore','PINESlot',28037),
        ('EmuCore','EnableCheats','false'),('EmuCore','EnableWideScreenPatches','false'),
        ('EmuCore/GS','Renderer',a.renderer),('SPU2/Output','Backend','Null'),
        ('Filenames','BIOS',a.bios.name),('UI','StartPaused','true' if a.state else 'false'),
        ('Hotkeys','HoldTurbo',''),('Hotkeys','FrameAdvance','Keyboard/Period')]:setting(section,key,value)
    with settings.open('w',encoding='utf-8') as out:cfg.write(out)
    bios_dir=work/'data/PCSX2/bios';bios_dir.mkdir(parents=True,exist_ok=True)
    bios=a.bios.read_bytes();(bios_dir/a.bios.name).write_bytes(bios)
    run=work/'run';run.mkdir(exist_ok=True,mode=0o700)
    auth=work/'xauthority-live';cookie=struct.pack('>HH',65535,0)
    for part in (str(a.display).encode(),b'MIT-MAGIC-COOKIE-1',secrets.token_bytes(16)):
        cookie+=struct.pack('>H',len(part))+part
    auth.write_bytes(cookie);auth.chmod(0o600)
    env=dict(os.environ,LD_LIBRARY_PATH=str(work/'sysroot/usr/lib/x86_64-linux-gnu')+':'+str(work/'squashfs-root/usr/lib'),
        XKB_BINDIR=str(work/'sysroot/usr/bin'),XAUTHORITY=str(auth),
        DISPLAY=f'127.0.0.1:{a.display}.0',QT_QPA_PLATFORM='xcb',
        XDG_CONFIG_HOME=str(work/'cfg'),XDG_RUNTIME_DIR=str(run),
        LANCE_EMU_REGISTRE=str(work/'registry'),LIBGL_ALWAYS_SOFTWARE='1')
    env.pop('WAYLAND_DISPLAY',None)
    xvfb=subprocess.Popen([str(work/'sysroot/usr/bin/Xvfb'),f':{a.display}','-screen','0','1280x960x24',
        '-auth',str(auth),'-nolisten','unix','-nolisten','local','-listen','tcp','-noreset',
        '-xkbdir',str(work/'sysroot/usr/share/X11/xkb')],env=env,
        stdout=(work/'xvfb-live.log').open('w'),stderr=subprocess.STDOUT)
    emulator=None
    def xdo(*args):
        subprocess.run([str(work/'sysroot/usr/bin/xdotool'),'getdisplaygeometry'],env=env,check=True,capture_output=True)
        return subprocess.run([str(work/'sysroot/usr/bin/xdotool'),*map(str,args)],env=env,
                              capture_output=True,text=True,check=True).stdout.strip()
    def windows():
        try:ids=xdo('search','--onlyvisible','--pid',emulator.pid).split()
        except subprocess.CalledProcessError:ids=[]
        return [dict(id=int(i),name=xdo('getwindowname',i)) for i in ids]
    def request(payload):
        with socket.create_connection(('127.0.0.1',28037),timeout=5) as sock:
            sock.sendall(struct.pack('<I',len(payload)+4)+payload)
            def recv(n):
                data=b''
                while len(data)<n:
                    part=sock.recv(n-len(data))
                    if not part:raise ConnectionError('PINE closed an incomplete response')
                    data+=part
                return data
            size=struct.unpack('<I',recv(4))[0]
            if not 5<=size<=650000:raise ValueError('Invalid PINE response size')
            reply=recv(size-4)
            if reply[0]:raise RuntimeError('PINE rejected the request; VM may not be running')
            return reply[1:]
    def words(addresses):
        data=request(b''.join(b'\x02'+struct.pack('<I',v) for v in addresses))
        if len(data)!=4*len(addresses):raise ValueError('Incomplete PINE word batch')
        return list(struct.unpack('<'+'I'*len(addresses),data))
    def key(key,seconds=.12):
        rows=windows()
        if not rows:raise RuntimeError('No emulator window')
        xdo('windowfocus','--sync',rows[0]['id'])
        xdo('keydown',key);time.sleep(seconds);xdo('keyup',key)
    def screenshot(name):
        from PIL import ImageGrab
        name=Path(name).name
        if not name.endswith('.png'):raise ValueError('Use a PNG name')
        os.environ['XAUTHORITY']=str(auth)
        path=work/name;ImageGrab.grab(xdisplay=env['DISPLAY']).save(path)
        return str(path)
    try:
        for _ in range(100):
            if xvfb.poll() is not None:raise RuntimeError('Private Xvfb failed; see its log')
            try:
                with socket.create_connection(('127.0.0.1',6000+a.display),timeout=.1):break
            except OSError:time.sleep(.1)
        else:raise TimeoutError('Private Xvfb did not start')
        env.update(LD_PRELOAD=str(work/'pine_tcp.so'),ALPHA_PS2_PINE_TCP_PORT='28037')
        cmd=['bash',str(ROOT/'third_party/hsfa/tools/bancs/lance_emu'),'--exec','--agent','alpha_ps2_oracle',
             '--empreinte',str(work/'loaded_fingerprint.txt'),'--',str(binary),'-earlyconsolelog',
             '-datapath',str(work/'data'),'-batch','-fastboot']
        if a.debugger:cmd+=['-debugger']
        if a.state:cmd+=['-statefile',str(a.state.resolve())]
        cmd+=['--',str(a.disc.resolve())]
        emulator=subprocess.Popen(cmd,env=env,stdout=(work/'pcsx2-live.log').open('w'),stderr=subprocess.STDOUT)
        manifest=dict(executable_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),
            bios_sha256=hashlib.sha256(bios).hexdigest(),bios_library_id='private backup reference',
            disc=str(a.disc.resolve()),disc_bytes=a.disc.stat().st_size,
            settings=str(settings),renderer=a.renderer,display=env['DISPLAY'],
            pine_transport='Original PINE payloads, listener restricted to 127.0.0.1:28037',
            resumed_state_sha256=hashlib.sha256(a.state.read_bytes()).hexdigest() if a.state else None,
            writes=('Real keys and one checked resident-menu routing byte; game code and game RAM untouched'
                    if a.allow_zero2alpha_route or a.allow_hyper_route else 'Real keyboard input only; no game RAM writes'))
        (work/'oracle_manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
        print(json.dumps(dict(started_pid=emulator.pid,display=env['DISPLAY'])),flush=True)
        for line in sys.stdin:
            try:
                c=json.loads(line);op=c['op'];result={}
                if op=='quit':break
                if op=='status':result=dict(process=emulator.poll(),windows=windows(),vm=struct.unpack('<I',request(b'\x0f'))[0])
                elif op=='windows':result=dict(process=emulator.poll(),windows=windows())
                elif op=='read':
                    addresses=[int(v,0) if isinstance(v,str) else v for v in c['addresses']]
                    result={f'{v:08x}':f'{n:08x}' for v,n in zip(addresses,words(addresses))}
                elif op=='watch_phase':
                    # Read original game state through its established A5 home;
                    # pause/save only via the emulator's normal hotkeys.
                    a5=words([0x70001114])[0]
                    if not 0x100000<=a5<0x1f00000 or a5&3:raise ValueError('Unexpected original A5 home')
                    target=list(c['phase'])
                    if len(target) not in (3,4):raise ValueError('Use three or four phase halfwords')
                    addresses=[a5+4*i for i in range(len(target))]
                    limit=min(55.,max(1.,float(c.get('seconds',30))))
                    until=time.monotonic()+limit;seen=[]
                    if c.get('key'):key(c['key'],.15)
                    while time.monotonic()<until:
                        state=[v&0xffff for v in words(addresses)]
                        if not seen or seen[-1]!=state:seen.append(state)
                        if state==target:
                            key('space',.03);time.sleep(.2)
                            if c.get('save'):key('F1',.03);time.sleep(.3)
                            result=dict(a5=a5,target=target,paused_phase=[v&0xffff for v in words(addresses)],
                                states=seen,capture=screenshot(c['name']))
                            break
                        time.sleep(.003)
                    else:raise TimeoutError('Original phase not reached: '+str(seen))
                elif op in ('route_zero2alpha','route_hyper'):
                    hyper=op=='route_hyper'
                    if not (a.allow_hyper_route if hyper else a.allow_zero2alpha_route):
                        raise ValueError('Diagnostic menu routing was not enabled')
                    # Original USA b module: file C900, execution base 1C8000.
                    # Preserve the original menu/game code; route its Alpha 2
                    # card through the original loader's existing ro4 record.
                    address=0x1D4901
                    before=request(b'\x02'+struct.pack('<I',address-1))
                    if before!=bytes([0,7,5,2]):raise ValueError('Original resident USA menu mapping differs')
                    target=8 if hyper else 3
                    request(b'\x04'+struct.pack('<I',address)+bytes([target]))
                    after=request(b'\x02'+struct.pack('<I',address-1))
                    if after!=bytes([0,target,5,2]):raise ValueError('Resident menu routing readback differs')
                    result=dict(source_module=203,source_table_file=0xC900,address=address,
                        original=7,diagnostic=target,target_module=544 if hyper else 348,
                        scope='Temporary original-menu data routing only; original game code and game RAM unmodified')
                    (work/('hyper_route.json' if hyper else 'zero2alpha_route.json')).write_text(json.dumps(result,indent=2)+'\n')
                elif op=='key':
                    rows=windows();target=c.get('window',rows[-1]['id'] if rows else None)
                    if target is None:raise RuntimeError('No emulator window')
                    xdo('windowfocus','--sync',target)
                    if c.get('click_render'):
                        xdo('mousemove','--window',target,320,240);xdo('click',1)
                    # XTest feeds the focused render widget's actual keyboard
                    # path; window-targeted XSendEvent can be ignored by SDL.
                    xdo('keydown',c['key']);time.sleep(min(.5,float(c.get('seconds',.12))))
                    xdo('keyup',c['key']);result=dict(window=target,key=c['key'])
                elif op=='screen':
                    result=dict(path=screenshot(c['name']))
                else:raise ValueError('Unknown oracle command')
                print(json.dumps(result),flush=True)
            except Exception as e:print(json.dumps(dict(error=str(e))),flush=True)
    finally:
        for proc in (emulator,xvfb):
            if proc is not None and proc.poll() is None:
                proc.terminate()
                try:proc.wait(timeout=8)
                except subprocess.TimeoutExpired:proc.kill();proc.wait()

if __name__=='__main__':main()
