"""Shared source adaptation for statically compiled SH4 PC game modules."""
import re
def adapt(source):
 source='#include "native_memory.h"\n#include "dream/runtime/sh4/native_control.h"\n'+source
 for kind in ['read','write']:
  for bits in [8,16,32,64]:source=source.replace(f'm.{kind}{bits}(',f'alpha::naomi::memory::{kind}{bits}(m,')
 calls=r'(?:call_indirect\(c,\s*m,\s*[^;]+?\);|fn_[0-9a-f]+\(c,\s*m\);|deliver_irq\(c,\s*m\);|trapa\(c,\s*m,\s*[^;]+?\);)'
 return re.sub(calls,lambda m:m[0]+' if(dream::sh4::native_control::state.pending)return;',source)
