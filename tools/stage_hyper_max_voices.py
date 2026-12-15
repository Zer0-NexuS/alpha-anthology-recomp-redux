"""Use the recovered MAX voice PCM and the commands assigned by its assembler."""
from collections import Counter
from pathlib import Path
import re
import struct
import wave

task=Path(__file__).resolve().parent
cache=task/'reconstruct/output/hsfa-travail/cache'
listing=(cache/'max_prep_ro9/outils_max/ag/prep/tout.s').read_text()
voices=cache/'max_regen/converti'
fighters={0x26:0x26,0x27:0x27,0x28:0x2D,0x29:0x2E}
rows=[]
for pl, cue, cmd in re.findall(r'^CMD_VOIX_([0-9A-F]{2})_E(\d+) equ \$([0-9a-f]+)',listing,re.M):
    command=int(cmd,16)
    fighter=fighters[int(pl,16)]
    with wave.open(str(voices/f'pl{pl.lower()}/voix/v{int(cue):02}.wav'),'rb') as sample:
        assert (sample.getnchannels(),sample.getsampwidth())==(1,2)
        frames=sample.getnframes()
        rows.append((command,fighter,sample.getframerate(),frames,sample.readframes(frames)))
for cue, cmd in re.findall(r'^CMD_VOIX_29_A_(\d+) equ \$([0-9a-f]+)',listing,re.M):
    path=task/'donor_common/psp'/f'A_{int(cue):03}.wav'
    with wave.open(str(path),'rb') as sample:
        assert (sample.getnchannels(),sample.getsampwidth())==(1,2)
        frames=sample.getnframes()
        rows.append((int(cmd,16),0x2E,sample.getframerate(),frames,sample.readframes(frames)))
assert len(rows)==143 and len({row[0] for row in rows})==len(rows)
out=task/'staged_install/data/hyper-max/voices.bin'
with out.open('wb') as target:
    target.write(b'HMAXVOC1'+struct.pack('<I',len(rows)))
    for command,fighter,rate,frames,pcm in sorted(rows):
        target.write(struct.pack('<HBBII',command,fighter,0,rate,frames)+pcm)
print(dict(Counter(fighter for _,fighter,*_ in rows)),out.stat().st_size)
