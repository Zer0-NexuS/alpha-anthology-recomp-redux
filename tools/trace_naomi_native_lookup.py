#!/usr/bin/env python3
"""Private debugger: log original native VMU lookup arguments, no emulation."""
import ctypes as C,os,signal,struct,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
lib=C.CDLL(None,use_errno=True);lib.ptrace.restype=C.c_long;lib.ptrace.argtypes=[C.c_ulong,C.c_ulong,C.c_void_p,C.c_void_p]
class Regs(C.Structure):
 _fields_=[(s,C.c_ulonglong)for s in 'r15 r14 r13 r12 rbp rbx r11 r10 r9 r8 rax rcx rdx rsi rdi orig_rax rip cs eflags rsp ss fs_base gs_base ds es fs gs'.split()]
def trace(req,pid,addr=0,data=0):
 C.set_errno(0);r=lib.ptrace(req,pid,C.c_void_p(addr),C.cast(data,C.c_void_p)if not isinstance(data,int)else C.c_void_p(data))
 if r==-1 and C.get_errno():raise OSError(C.get_errno(),os.strerror(C.get_errno()))
 return r
def main():
 os.chdir(ROOT);exe=ROOT/'build/naomi_patch10/vmu-probe';symbol='dream::gen::fn_8c34a5f8(dream::sh4::Ctx&, dream::Memory&)'
 rows=subprocess.check_output(['nm','-C',str(exe)],text=True).splitlines();address=int(next(s.split()[0]for s in rows if s.endswith(symbol)),16)
 work=ROOT/'build/naomi_patch10/lookup-debug';work.mkdir(exist_ok=True);card=ROOT/'build/naomi_patch10/custom-confirmed/card.bin';(work/'card.bin').write_bytes(card.read_bytes())
 env=dict(os.environ,ALPHA_TEST_ENGLISH='1',ALPHA_TEST_CAPTURE='2299',ALPHA_TEST_INPUT='tests/naomi_vmu_custom_inputs.txt')
 pid=os.fork()
 if pid==0:
  trace(0,0);os.execve(exe,[str(exe),'../upload/sfz3ugd.bin',str(work),'2400'],env)
 status=os.waitpid(pid,0)[1];assert os.WIFSTOPPED(status)
 try:
  trace(0x4200,pid,0,0x100000);original=trace(1,pid,address)&((1<<64)-1);trap=(original&~255)|0xcc;trace(4,pid,address,trap);fd=os.open(f'/proc/{pid}/mem',os.O_RDONLY);trace(7,pid)
  while True:
   _,status=os.waitpid(pid,0)
   if os.WIFEXITED(status):print('NATIVE_DEBUG_EXIT',os.WEXITSTATUS(status));break
   if os.WIFSIGNALED(status):raise RuntimeError(f'Native child signal{os.WTERMSIG(status)}')
   regs=Regs();trace(12,pid,0,C.byref(regs))
   if os.WSTOPSIG(status)==signal.SIGTRAP and regs.rip==address+1:
    ctx=struct.unpack('<26I',os.pread(fd,104,regs.rdi));ram=struct.unpack('<Q',os.pread(fd,8,regs.rsi+272))[0];name=os.pread(fd,16,ram+(ctx[5]&0x1ffffff));country=os.pread(fd,1,ram+0x446a69)[0]
    print('NATIVE_VMU_LOOKUP',dict(caller=hex(ctx[24]),port=ctx[4],name=name.hex(),text=name.split(b'\0')[0].decode('ascii','replace'),country=country),flush=True)
    regs.rip=address;trace(4,pid,address,original);trace(13,pid,0,C.byref(regs));trace(9,pid);os.waitpid(pid,0);trace(4,pid,address,trap);trace(7,pid)
   else:trace(7,pid,0,0 if os.WSTOPSIG(status)==signal.SIGTRAP else os.WSTOPSIG(status))
 finally:
  try:os.kill(pid,signal.SIGKILL)
  except ProcessLookupError:pass
if __name__=='__main__':main()
