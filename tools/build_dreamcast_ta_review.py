#!/usr/bin/env python3
from pathlib import Path
import subprocess
from build_naomi_check import ROOT,DREAM,RUNTIME,objects
w=ROOT/'build/dreamcast_ta_review';sdk=Path('/tmp/alpha-naomi-graphics/sysroot');render=DREAM/'render'
sources=[RUNTIME/'src/mem/dc_memory.cpp',ROOT/'tests/dreamcast_ta_review.cpp',ROOT/'src/naomi/draw_packet.cpp',*[render/'src'/s for s in ['display_list.cpp','background.cpp','framebuffer.cpp','vk/context.cpp']]]
inc=[ROOT/'tests',ROOT/'src/naomi',RUNTIME/'include',render/'include',sdk/'usr/include'];compiled=objects('g++',sources,inc,w/'objects',[])
exe=w/'ta-review';subprocess.run(['g++',*map(str,compiled),'-l:libvulkan.so.1','-o',str(exe)],check=True);print(exe)
