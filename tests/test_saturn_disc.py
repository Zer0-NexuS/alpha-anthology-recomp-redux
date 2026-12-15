"""Synthetic Saturn disc tests; they do not establish retail-game compatibility."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from saturn_disc import DataTrackView, RawChd, SaturnIso, SYNC, parse_ip, parse_track


def record(name, lba, size, directory=False):
    b = bytearray(33 + len(name) + (not len(name) % 2))
    b[0] = len(b)
    struct.pack_into('<I', b, 2, lba)
    struct.pack_into('>I', b, 6, lba)
    struct.pack_into('<I', b, 10, size)
    struct.pack_into('>I', b, 14, size)
    b[25], b[28], b[31], b[32] = 2 if directory else 0, 1, 1, len(name)
    b[33:33+len(name)] = name
    return b


def fixture():
    b = bytearray(32 * 2048)
    b[:16] = b'SEGA SEGASATURN '
    b[0x20:0x2a] = b'T-1246G   '
    b[0x60:0x60+112] = b'SYNTHETIC TOOL TEST ONLY'.ljust(112, b' ')
    struct.pack_into('>I', b, 0xe0, 0x800)
    struct.pack_into('>I', b, 0xf0, 0x06004000)
    pvd = memoryview(b)[16*2048:17*2048]
    pvd[:7] = b'\x01CD001\x01'
    pvd[40:72] = b'SYNTHETIC SATURN FIXTURE'.ljust(32, b' ')
    struct.pack_into('<I', pvd, 80, 32)
    struct.pack_into('>I', pvd, 84, 32)
    struct.pack_into('<H', pvd, 128, 2048)
    struct.pack_into('>H', pvd, 130, 2048)
    root = record(b'\x00', 20, 2048, True)
    pvd[156:156+len(root)] = root
    child = record(b'0TEST.BIN;1', 21, 6)
    b[20*2048:20*2048+len(child)] = child
    b[21*2048:21*2048+6] = bytes.fromhex('e001000b0009')
    return b


class MemoryChd:
    unit = 2448

    def __init__(self, cooked, raw=True):
        self.data = bytearray()
        for offset in range(0, len(cooked), 2048):
            sector = bytearray(self.unit)
            if raw:
                sector[:12] = SYNC
                sector[15] = 1
            start = 16 if raw else 0
            sector[start:start+2048] = cooked[offset:offset+2048]
            self.data += sector
        self.logical = len(self.data)
        self.metadata = [f'TRACK:1 TYPE:{"MODE1_RAW" if raw else "MODE1"} SUBTYPE:NONE '
                         f'FRAMES:{len(cooked)//2048} PREGAP:0 PGTYPE:MODE1 PGSUB:NONE POSTGAP:0']

    def raw(self, offset, count):
        if offset < 0 or count < 0 or offset + count > self.logical:
            raise ValueError('fixture read outside span')
        return bytes(self.data[offset:offset+count])


class SaturnDiscTests(unittest.TestCase):
    def test_cooked_and_raw_identical(self):
        data = fixture()
        for is_raw in (False, True):
            iso = SaturnIso(MemoryChd(data, is_raw))
            self.assertEqual(iso.read(0, len(data)), bytes(data))
            self.assertEqual(iso.entries, [dict(path='/0TEST.BIN', lba=21, size=6, directory=False,
                                               first_data_track_readable=True)])
            self.assertEqual(parse_ip(iso.read(0, 2048))['first_read_address'], 0x06004000)

    def test_read_across_sector_boundaries(self):
        data = fixture()
        view = DataTrackView(MemoryChd(data))
        for at, count in [(2040, 30), (0, 65536), (65530, 20)]:
            view.seek(at)
            self.assertEqual(view.read(count), bytes(data[at:at+count]))
        with self.assertRaises(ValueError): view.seek(65537)
        with self.assertRaises(ValueError): view.read(-1)

    def test_audio_tracks_retained(self):
        raw = MemoryChd(fixture())
        text = 'TRACK:2 TYPE:AUDIO SUBTYPE:NONE FRAMES:100 PREGAP:150 PGTYPE:AUDIO PGSUB:NONE POSTGAP:0'
        raw.metadata.append(text)
        view = DataTrackView(raw)
        self.assertEqual(view.tracks[1], parse_track(text))
        self.assertEqual(view.size, 32 * 2048)

    def test_unsupported_data_layout_stops(self):
        for replacement in ('TYPE:AUDIO', 'TYPE:MODE2_RAW'):
            raw = MemoryChd(fixture())
            raw.metadata[0] = raw.metadata[0].replace('TYPE:MODE1_RAW', replacement)
            with self.assertRaisesRegex(ValueError, 'first MODE1'): DataTrackView(raw)
        raw = MemoryChd(fixture())
        raw.metadata[0] = raw.metadata[0].replace('PREGAP:0', 'PREGAP:1')
        with self.assertRaises(ValueError): DataTrackView(raw)

    def test_nonconsecutive_and_malformed_tracks(self):
        with self.assertRaises(ValueError): parse_track('TRACK:1 TYPE:MODE1 FRAMES:10')
        raw = MemoryChd(fixture())
        raw.metadata[0] = raw.metadata[0].replace('TRACK:1', 'TRACK:2')
        with self.assertRaises(ValueError): DataTrackView(raw)

    def test_bad_sector_header(self):
        raw = MemoryChd(fixture())
        raw.data[15] = 2
        with self.assertRaisesRegex(ValueError, 'sector header'): DataTrackView(raw).read(1)

    def test_bad_ip_and_wrong_game(self):
        for data in (b'abc', bytes(2048)):
            with self.assertRaises(ValueError): parse_ip(data)
        data = fixture()
        data[0x20:0x2a] = b'T-OTHER   '
        with self.assertRaisesRegex(ValueError, 'Unexpected Saturn product'): parse_ip(data)

    def test_pvd_and_root_byte_order_mismatch(self):
        for offset in (84, 130, 162, 170):
            data = fixture()
            data[16*2048+offset] ^= 1
            with self.assertRaises(ValueError): SaturnIso(MemoryChd(data))

    def test_volume_bounds(self):
        data = fixture()
        struct.pack_into('<I', data, 16*2048+80, 33)
        struct.pack_into('>I', data, 16*2048+84, 33)
        with self.assertRaisesRegex(ValueError, 'volume extent'): SaturnIso(MemoryChd(data))

    def test_volume_includes_audio_without_reading_it_as_data(self):
        data = fixture()
        struct.pack_into('<I', data, 16*2048+80, 132)
        struct.pack_into('>I', data, 16*2048+84, 132)
        child = record(b'MUSIC.BIN;1', 32, 2048)
        data[20*2048:21*2048] = bytes(2048)
        data[20*2048:20*2048+len(child)] = child
        raw = MemoryChd(data)
        raw.metadata.append('TRACK:2 TYPE:AUDIO SUBTYPE:NONE FRAMES:100 PREGAP:150 PGTYPE:VAUDIO PGSUB:NONE POSTGAP:0')
        iso = SaturnIso(raw)
        self.assertEqual(iso.size, 132*2048)
        self.assertFalse(iso.entries[0]['first_data_track_readable'])
        with self.assertRaisesRegex(ValueError, 'short ISO read'): iso.read(32*2048, 2048)

    def test_real_chd_library_rejects_non_chd(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'wrong.chd'
            path.write_bytes(fixture())
            with self.assertRaisesRegex(ValueError, 'CHD open'): RawChd(path)

    def test_upstream_inspector_same_synthetic_disc(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'fixture.iso'
            path.write_bytes(fixture())
            run = subprocess.run([str(ROOT/'build/saturn/tools/saturn-inspect'), 'inspect', str(path)],
                                 capture_output=True, text=True, check=True)
            for text in ('T-1246G', '0x06004000', '/0TEST.BIN', '1 files'):
                self.assertIn(text, run.stdout)


if __name__ == '__main__':
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(SaturnDiscTests)
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    (ROOT/'evidence/saturn_disc_tests.json').write_text(json.dumps(dict(
        tests=result.testsRun, failures=len(result.failures), errors=len(result.errors),
        passed=result.wasSuccessful(), scope='Synthetic cooked/raw data-track, metadata, ISO, IP and upstream parity',
        retail_chd_tested=False, native_game_built=False), indent=2)+'\n')
    sys.exit(not result.wasSuccessful())
