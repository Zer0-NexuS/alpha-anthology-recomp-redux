#!/usr/bin/env python3
"""Isolated private X11 display for menu captures and real GPU swapchain APIs."""
import os,secrets,socket,struct,subprocess,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
work=ROOT/'build/publicity16/window-check';work.mkdir(parents=True,exist_ok=True)
x11=Path('/tmp/alpha-ps2-oracle/sysroot');display=155
auth=work/'xauthority';cookie=struct.pack('>HH',65535,0)
for item in [str(display).encode(),b'MIT-MAGIC-COOKIE-1',secrets.token_bytes(16)]:cookie+=struct.pack('>H',len(item))+item
auth.write_bytes(cookie);auth.chmod(0o600)
env=dict(os.environ,DISPLAY=f'127.0.0.1:{display}.0',XAUTHORITY=str(auth),SDL_VIDEO_DRIVER='x11',LD_LIBRARY_PATH='/tmp/alpha-publicity-validation:'+str(x11/'usr/lib/x86_64-linux-gnu')+':/tmp/alpha-naomi-graphics/sysroot/usr/lib/x86_64-linux-gnu',VK_DRIVER_FILES='/tmp/alpha-naomi-graphics/sysroot/usr/share/vulkan/icd.d/lvp_icd.json',LP_NUM_THREADS='4',XKB_BINDIR=str(x11/'usr/bin'))
env.pop('WAYLAND_DISPLAY',None)
with (work/'X11.log').open('w')as log:
 server=subprocess.Popen([str(x11/'usr/bin/Xvfb'),f':{display}','-screen','0','1920x1080x24','-auth',str(auth),'-nolisten','unix','-nolisten','local','-listen','tcp','-noreset','-xkbdir',str(x11/'usr/share/X11/xkb')],env=env,stdout=log,stderr=subprocess.STDOUT)
 try:
  deadline=time.monotonic()+10
  while True:
   if server.poll()is not None:raise RuntimeError('Private display failed')
   try:
    with socket.create_connection(('127.0.0.1',6000+display),timeout=.2):break
   except OSError:
    if time.monotonic()>deadline:raise RuntimeError('Private display did not start')
    time.sleep(.1)
  with (work/'Swapchain.log').open('w')as out:subprocess.run([str(ROOT/'build/publicity16/swapchain-test')],env=env,cwd=ROOT,stdout=out,stderr=subprocess.STDOUT,check=True)
  with (work/'Selector.log').open('w')as out:subprocess.run([str(ROOT/'build/publicity16/selector-menu-test'),str(ROOT/'build/runtime/menu'),str(work/'selector')],env=dict(env,SDL_RENDER_DRIVER='software'),cwd=ROOT,stdout=out,stderr=subprocess.STDOUT,check=True)
 finally:
  server.terminate();server.wait(timeout=10)
print('Private display: real VSync/fullscreen calls and selector captures passed; Windows execution remains unmeasured.')
