"""Connect retained Alpha 2 speed tables to their native cadence schedulers."""

SITES = {
    ('gold', 'ro6'): (0x86658, {
        'native_050.cpp': (('03332A', '033330'),),
        'native_056.cpp': (('04209C', '0420A2'), ('0421B6', '0421BC')),
    }),
    ('zero2alpha', 'zero2alpha'): (0x82E68, {
        'native_052.cpp': (('03310E', '033114'),),
        'native_058.cpp': (('041ED8', '041EDE'),),
        'native_059.cpp': (('041FF2', '041FF8'),),
    }),
}


def restore_alpha2_speed(edition, source, filename, text):
    # The recovered code still loads the table and the index at all three
    # sites. Alpha 2 writes that byte to A5+117, where Gold's scheduler also
    # reads it. The two Free-mode sites already resolve the player's choice.
    table, files = SITES.get((edition, source), (0, {}))
    for setup, continuation in files.get(filename, ()):
        start = text.index(f'    // {setup}: lea ${table:X},a0')
        end = text.index(f'    // {continuation}:', start)
        block = text[start:end]
        if block.count('c.a[0] = ea1;') != 1 or f'const uint32_t ea1 = 0x{table:X}u;' not in block:
            raise ValueError(f'{edition} speed table setup changed at {setup}')
        restore = ('    {\n'
                   '        // Apply the native cadence profile using the retained table.\n'
                   '        const uint32_t speed = c.d[0] & 0xFFu;\n'
                   '        if (speed < 5u) W8(c, c.a[5] + 0x117u, R8(c, (c.a[0] + speed) ^ 1u));\n'
                   '    }\n')
        text = text[:end] + restore + text[end:]
    return text
