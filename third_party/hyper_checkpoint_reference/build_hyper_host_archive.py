#!/usr/bin/env python3
"""Build the direct Upper CPU archive from the bundled generated source."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse
import subprocess

aot=Path(__file__).resolve().parent/'native_upper_rebuild/aot'
support=aot/'host_support'
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--cxx',default='x86_64-w64-mingw32-g++-posix')
parser.add_argument('--cc',default='x86_64-w64-mingw32-gcc-posix')
parser.add_argument('--ar',default='x86_64-w64-mingw32-ar')
parser.add_argument('--jobs',type=int,default=4)
parser.add_argument('--output',type=Path,default=aot.parents[1]/'build/hyper_host.a')
args=parser.parse_args()
work=args.output.resolve().parent/'upper_host_objects';work.mkdir(parents=True,exist_ok=True)
def run(argv):subprocess.run(argv,check=True)
common=['-O2','-std=c++17','-fno-strict-aliasing','-DUPPER_HOST_CHECK','-ffunction-sections','-fdata-sections',
        '-I'+str(aot),'-I'+str(aot/'platform'),'-I'+str(support),'-I'+str(support/'vendor/iris/src')]
sources=sorted((aot/'hyper_generated').glob('upper_*.cpp'))
if len(sources)!=68:raise RuntimeError('Expected 68 Hyper game and shared code units')
def block(source):
    obj=work/(source.stem+'.o');run([args.cxx,*common,'-c',str(source),'-o',str(obj)]);return obj
with ThreadPoolExecutor(max_workers=args.jobs) as pool:objects=list(pool.map(block,sources))
for source,obj in ((aot/'hyper_host_table.cpp',work/'hyper_host_table.o'),
                   (aot/'arcade_adaptations.cpp',work/'arcade_adaptations.o'),
                   (support/'vendor/iris/src/ee/vu_cached.cpp',work/'vu.o')):
    run([args.cxx,*common,'-c',str(source),'-o',str(obj)]);objects.append(obj)
sf=aot/'vendor/softfloat/source'
names='f32_add f32_sub f32_mul f32_div f32_sqrt f32_eq f32_lt f32_le i32_to_f32 f32_to_i32_r_minMag softfloat_state s_addMagsF32 s_subMagsF32 s_roundPackToF32 s_normRoundPackToF32 s_normSubnormalF32Sig s_shiftRightJam32 s_shiftRightJam64 s_shortShiftRightJam64 s_countLeadingZeros8 s_countLeadingZeros32 s_countLeadingZeros64 s_approxRecip32_1 s_approxRecip_1Ks s_approxRecipSqrt32_1 s_approxRecipSqrt_1Ks'.split()
float_sources=[sf/(n+'.c') for n in names]+[sf/'8086-SSE'/(n+'.c') for n in ('s_propagateNaNF32UI','softfloat_raiseFlags')]+[aot/'float_math.c']
float_flags=['-O2','-std=c11','-DSOFTFLOAT_FAST_INT64','-DINLINE_LEVEL=5',
             '-I'+str(aot/'softfloat_platform'),'-I'+str(sf/'8086-SSE'),'-I'+str(sf/'include')]
def floating(source):
    obj=work/('float_'+source.stem+'.o');run([args.cc,*float_flags,'-c',str(source),'-o',str(obj)]);return obj
with ThreadPoolExecutor(max_workers=args.jobs) as pool:objects.extend(pool.map(floating,float_sources))
run([args.ar,'rcs',str(args.output.resolve()),*map(str,objects)])
print(args.output.resolve())
