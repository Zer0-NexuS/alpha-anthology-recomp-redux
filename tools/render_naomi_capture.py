#!/usr/bin/env python3
"""Build the existing native PVR rasterizer and render a captured NAOMI frame headlessly."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
from build_naomi_check import ROOT,DREAM,RUNTIME,objects

def graphics_environment(sysroot):
    return dict(os.environ,LD_LIBRARY_PATH=str(sysroot/'usr/lib/x86_64-linux-gnu'),
                VK_DRIVER_FILES=str(sysroot/'usr/share/vulkan/icd.d/lvp_icd.json'))

def graphics_inputs(sysroot,work):
    work.mkdir(parents=True,exist_ok=True)
    env=graphics_environment(sysroot)
    render=DREAM/'render';generated=work/'shaders';generated.mkdir(exist_ok=True)
    for name in ['geometry.vert','geometry.frag']:
        sym=name.replace('.','_');inc=generated/(sym+'.inc');header=generated/(sym+'.h')
        subprocess.run([str(sysroot/'usr/bin/glslc'),'--target-env=vulkan1.1','-O','-mfmt=c',
                        '-o',str(inc),str(render/'shaders'/name)],env=env,check=True)
        header.write_text('#pragma once\n#include <cstdint>\nstatic const std::uint32_t '+sym+'[] = '+inc.read_text()+';\n')
    names=['display_list.cpp','texture.cpp','framebuffer.cpp','background.cpp','fog.cpp',
           'vk/context.cpp','vk/resources.cpp','vk/renderer.cpp','vk/texture_cache.cpp','vk/offscreen.cpp']
    return [render/'src'/s for s in names],[RUNTIME/'include',render/'include',generated,sysroot/'usr/include']

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('capture',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--sysroot',type=Path,default=Path('/tmp/alpha-naomi-graphics/sysroot'))
    p.add_argument('--work',type=Path,default=Path('/tmp/alpha-naomi-graphics/build'))
    a=p.parse_args()
    env=graphics_environment(a.sysroot)
    src,include=graphics_inputs(a.sysroot,a.work)
    src=[ROOT/'tests/naomi_render_capture.cpp',RUNTIME/'src/mem/dc_memory.cpp',*src]
    obj=objects('g++',src,include,a.work/'objects',[])
    exe=a.work/'naomi_render_capture'
    subprocess.run(['g++',*[str(x) for x in obj],'-l:libvulkan.so.1','-o',str(exe)],check=True)
    rgba=a.work/'frame.rgba'
    result=subprocess.run([str(exe),str(a.capture),str(rgba)],env=env,text=True,capture_output=True)
    print(result.stdout+result.stderr,end='');result.check_returncode()
    from PIL import Image
    Image.frombytes('RGBA',(640,480),rgba.read_bytes()).save(a.output)
    evidence={'native_capture_prefix':str(a.capture),'rasterizer':'dream-recomp Vulkan',
              'cpu_execution':'none in rasterizer; input from native SH4/AICA run',
              'host':'Linux lavapipe, not Windows performance validation',
              'render_width':640,'render_height':480,'result':result.stdout.strip(),
              'sha256':{ext:hashlib.sha256(a.capture.with_suffix('.'+ext).read_bytes()).hexdigest()
                        for ext in ['ta','vram','regs']},
              'image_sha256':hashlib.sha256(a.output.read_bytes()).hexdigest()}
    a.output.with_suffix('.json').write_text(json.dumps(evidence,indent=2)+'\n')

if __name__=='__main__':main()
