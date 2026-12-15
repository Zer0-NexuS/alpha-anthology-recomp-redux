"""Restore Alpha's original VS actor origins and fast-forward landing point."""
import hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ANCHOR = '    // 01B4BC: move.w 0x0(a0,d1.w),d4 3830 1000\n'
ORIGINS = """    // Alpha e206 stores both fixed-point start positions before the velocities.
    // Recovery kept the velocity reads and dropped the two position stores.
    {
        const uint32_t row = c.a[0] + S16(c.d[1]) - 8u;
        const uint32_t actor = c.a[6];
        // The table lists the high words first. Actor longs are low-word first.
        W16(c, actor + 0x10u, R16(c, row + 2u));
        W16(c, actor + 0x12u, R16(c, row));
        W16(c, actor + 0x14u, R16(c, row + 6u));
        W16(c, actor + 0x16u, R16(c, row + 4u));
        c.cycles += 52;
    }
"""


def repair(output, *, apply=False):
    original = (ROOT / 'cache/menu/native-options/alpha.module').read_bytes()
    assert hashlib.sha256(original).hexdigest() == (
        '6049bda3a1196e0cc09d4a35ed1cd74259685c96bc7d38f75c1d4b29bd2be84d'
    )
    # These two source operations write the 16.16 X and Y words to the actor.
    assert original[0xcfd9c:0xcfda0].hex() == '100043ac'
    assert original[0xcfe10:0xcfe14].hex() == '140043ac'
    rows = bytes.fromhex(
        '800100002001000000f000f780ffcbff'
        '00000000a0ff00000010000980003500'
    )
    assert original[0x1f7ad0:0x1f7af0] == rows
    program = (ROOT / 'cache/anthology/recovered_ro1/program.bin').read_bytes()
    native_rows = bytes(byte for i in range(0, len(rows), 2) for byte in rows[i:i+2][::-1])
    assert program[0x4ff10:0x4ff30] == native_rows
    assert program[0x1b4b6:0x1b4c0].hex() == '41f90004ff1838301000'
    path = output / 'native_031.cpp'
    source = path.read_text()
    assert source.count(ANCHOR) == 1
    if apply and ORIGINS not in source:
        path.write_text(source.replace(ANCHOR, ORIGINS + ANCHOR))
    else:
        assert source.count(ORIGINS + ANCHOR) == 1, 'Missing original Alpha VS actor origins'

    # The fast-forward branch still lands both actors at Y=96 before drawing
    # the flash. The recovered branch used 255, clipping both letters.
    skip_origin = bytes.fromhex('6000033c0070023c1011428c140043ac')
    for address in (0xa3d00, 0xa3dc4):
        assert original[address:address + len(skip_origin)] == skip_origin
    path = output / 'native_029.cpp'
    source = path.read_text()
    for address in ('01597A', '0159BC'):
        key = f'    // {address}: move.l #$FF,0x14(a4)   297C 0000 00FF 0014\n'
        start = source.index(key)
        end = source.index('    // ', start + len(key))
        segment = source[start:end]
        before = '        const uint32_t value = 0xFFu;'
        after = '        const uint32_t value = 0x60u; // Original e206 fast-forward landing Y.'
        if apply and before in segment:
            assert segment.count(before) == 1 and after not in segment
            source = source[:start] + segment.replace(before, after) + source[end:]
        else:
            assert segment.count(after) == 1 and before not in segment
    if apply:
        path.write_text(source)
