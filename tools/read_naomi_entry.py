#!/usr/bin/env python3
"""Decode the pinned Flycast V59 AICA entry capture, checking raw sidecars.

Diagnostic format reader only. This does not install a firmware state in the
native runtime. Field order/types follow Flycast v2.7 aica_if.cpp::serialize,
dsp.h::DSPState::serialize, sgc_if.cpp::serialize and stdclass.cpp::RamRegion.
No C++ struct padding occurs in this serializer.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct


class Reader:
    def __init__(self, data):
        self.data = data
        self.offset = 0

    def take(self, size):
        result = self.data[self.offset:self.offset+size]
        if len(result) != size:
            raise ValueError('Truncated AICA state')
        self.offset += size
        return result

    def value(self, fmt='I'):
        values = struct.unpack('<'+fmt, self.take(struct.calcsize('<'+fmt)))
        return values[0] if len(values) == 1 else list(values)

    def boolean(self):
        value = self.value('B')
        if value not in (0, 1):
            raise ValueError('Invalid serialized boolean')
        return bool(value)


def read(prefix):
    meta = json.loads(prefix.with_suffix('.json').read_text())
    raw = prefix.with_suffix('.aica').read_bytes()
    if meta['pc'] & 0x1fffffff != 0x0c021000 or meta['aram_bytes'] != 0x800000:
        raise ValueError('Unexpected entry point/platform')
    if len(raw) != meta['aica_serialized_bytes']:
        raise ValueError('Serialized size differs from observer metadata')
    r = Reader(raw)
    version = r.value('i')
    if version != 854:  # V16=811; V59=854
        raise ValueError('Only pinned Flycast V59 NAOMI captures are supported')
    arm = dict(aica_interr=r.boolean(), aica_reg_l=r.value(),
               e68k_out=r.boolean(), e68k_reg_l=r.value(), e68k_reg_m=r.value(),
               registers=r.value('49I'), irq_enable=r.boolean(), fiq_enable=r.boolean(),
               mode=r.value('i'), enabled=r.boolean(), cycle_balance=r.value('i'))
    dsp = dict(temp=r.value('128i'), mems=r.value('32i'), mixs=r.value('16i'),
               rbp=r.value(), rbl=r.value(), mdec_ct=r.value())
    timers = [dict(left=r.value('i'), step=r.value()) for _ in range(3)]
    aram = r.take(0x800000)
    control = dict(vreg=r.value(), arm_reset=r.value(), rtc_enabled=r.value(), rtc=r.value())
    registers = r.take(0x8000)
    channels = []
    for _ in range(64):
        channel = dict(sa=r.value(), ca=r.value(), step=r.value(), s0=r.value('i'), s1=r.value('i'),
                       looped=r.value('B'), last_quant=r.value('i'), loopstart_quant=r.value('i'),
                       loopstart_prev=r.value('i'), in_loop=r.boolean(), noise=r.value(),
                       aeg_value=r.value('i'), aeg_state=r.value('i'), feg_value=r.value(),
                       feg_state=r.value('i'), feg_prev1=r.value('i'), feg_prev2=r.value('i'),
                       feg_fract=r.value('i'), lfo_counter=r.value(), lfo_state=r.value('B'),
                       enabled=r.boolean())
        if channel['aeg_state'] not in range(4) or channel['feg_state'] not in range(4):
            raise ValueError('Invalid serialized envelope state')
        channels.append(channel)
    beep = dict(active=r.boolean(), attenuation=r.value('i'), wave_index=r.value(), wave_step=r.value('i'))
    cdda = r.take(2352)
    cdda_index = r.value()
    midi = r.take(r.value())
    if r.offset != len(raw):
        raise ValueError('Unexpected trailing AICA state')
    raw_arm = prefix.with_suffix('.arm').read_bytes()
    if len(raw_arm) != 200 or struct.pack('<49I', *arm['registers']) != raw_arm[:196]:
        raise ValueError('Serialized ARM registers differ from direct sidecar')
    if aram != prefix.with_suffix('.aram').read_bytes():
        raise ValueError('Serialized ARAM differs from direct sidecar')
    if registers != prefix.with_suffix('.registers').read_bytes():
        raise ValueError('Serialized AICA registers differ from direct sidecar')
    if (arm['registers'][46], arm['enabled'], arm['mode'], arm['cycle_balance']) != (
            meta['arm_pc'], meta['arm_enabled'], meta['arm_mode'], meta['arm_cycle_balance']):
        raise ValueError('Serialized ARM state differs from observer metadata')
    for timer in timers:
        if timer['step'] not in [1<<i for i in range(8)] or not 0 < timer['left'] <= timer['step']:
            raise ValueError('Invalid timer state')
    reg_values = {f'{off:04x}':struct.unpack_from('<H',registers,off)[0]
                  for off in (0x2800,0x2804,0x2890,0x2894,0x2898,0x289c,0x28a0,0x28a8,0x28ac,0x28b0,0x28b4,0x28b8)}
    return dict(scope='Original pre-instruction-entry AICA reference; not native gameplay acceptance.',
                version=version, metadata=meta, arm=arm, dsp=dsp, timers=timers, control=control,
                registers=reg_values, channels=channels, active_channels=sum(c['enabled'] for c in channels),
                beep=beep, cdda_nonzero=any(cdda), cdda_index=cdda_index, midi_bytes=len(midi),
                aica_sha256=hashlib.sha256(raw).hexdigest(), aram_sha256=hashlib.sha256(aram).hexdigest(),
                raw_sidecars_equal=True, bytes_consumed=r.offset)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('prefix', type=Path)
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    result = read(args.prefix)
    if args.output:
        args.output.write_text(json.dumps(result,indent=2)+'\n')
    compact = {k:v for k,v in result.items() if k not in ('channels','dsp','arm')}
    compact['arm'] = {k:v for k,v in result['arm'].items() if k != 'registers'}
    print(json.dumps(compact,indent=2))


if __name__ == '__main__':
    main()
