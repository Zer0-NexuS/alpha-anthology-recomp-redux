"""Test the public build entry point without a game cache or a Windows SDK."""
from contextlib import redirect_stderr
import hashlib
import io
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import build_v13 as build


class BuildHelper(unittest.TestCase):
    def test_driver_names_survive_llvm_symlinks(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'bin').mkdir()
            wrapper = root / 'bin/clang-target-wrapper.sh'
            wrapper.touch()
            drivers = build.drivers(root)
            for driver in drivers:
                driver.symlink_to(wrapper)
            self.assertEqual(build.drivers(root), drivers)
            self.assertEqual(drivers[1].name, 'x86_64-w64-mingw32-clang++')

    def test_collection_inputs_and_sound_routes(self):
        args = build.collection_args(False)
        self.assertNotIn('--frontend-only', args)
        self.assertEqual(build.collection_args(True), args + ['--frontend-only'])
        self.assertEqual(args[args.index('--restored-receipt') + 1], build.RECEIPT)
        for option, name in [('--sound-generated', 'alpha3'), ('--additional-sound', 'upper')]:
            self.assertEqual(args[args.index(option) + 1], build.NATIVE / f'{name}_finisher_sound')
        routes = {args[i + 1]: args[i + 2:i + 4] for i, key in enumerate(args) if key == '--linked-game'}
        self.assertEqual(len(routes), 8)
        self.assertEqual(routes['sfz3mix'], [build.NATIVE / 'mix/main', build.NATIVE / 'mix/sound'])
        for name in ('alpha2', 'zero2alpha', 'hyper_max'):
            self.assertEqual(routes[name], [build.AOT / f'{name}_linked', '-'])
        for name in ('gold', 'alpha', 'gemfighter', 'hyper'):
            self.assertEqual(routes[name][1], build.AOT / f'{name}_sound_linked')

    def test_sound_rejects_extra_files_and_stale_content(self):
        with TemporaryDirectory() as tmp:
            folder = Path(tmp)
            names = ['z80_000.cpp', 'z80_001.cpp', 'z80_decl.h', 'z80_table.cpp']
            for name in names:
                (folder / name).write_bytes(name.encode())
            digest = hashlib.sha256(b''.join(hashlib.sha256(n.encode()).digest() for n in names))
            build.check_sound(folder, digest.hexdigest())
            (folder / names[0]).write_bytes(b'changed')
            with self.assertRaisesRegex(ValueError, 'differs'):
                build.check_sound(folder, digest.hexdigest())
            (folder / 'z80_002.cpp').touch()
            with self.assertRaisesRegex(ValueError, 'unexpected'):
                build.check_sound(folder, digest.hexdigest())

    def test_launcher_check_has_no_private_dependencies_or_build_side_effects(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            sdk = root / 'sdk'
            for path in ('include/sodium.h', 'include/sodium/version.h', 'lib/libsodium.a'):
                (sdk / path).parent.mkdir(parents=True, exist_ok=True)
                (sdk / path).touch()
            with patch.multiple(build, ROOT=root, SDK=sdk), patch.object(build, 'run_build') as run, \
                    patch.object(build, 'drivers', return_value=[Path(sys.executable)] * 2), \
                    patch.object(subprocess, 'check_output', return_value='x86_64-w64-mingw32'), \
                    patch.object(sys, 'argv', ['build_v13.py', 'launcher', '--check']):
                build.main()
                run.assert_not_called()
                self.assertFalse((root / 'build').exists())

    def test_invalid_combinations_stop_before_build(self):
        for flags in (['launcher', '--frontend-only'], ['launcher', '--jobs', '0'],
                      ['collection', '--check', '--frontend-only']):
            with self.subTest(flags=flags), patch.object(sys, 'argv', ['build_v13.py', *flags]), \
                    redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as error:
                build.main()
            self.assertEqual(error.exception.code, 2)

    def test_failed_build_preserves_old_pair_outside_output_path(self):
        with TemporaryDirectory() as tmp:
            exe = Path(tmp) / 'AlphaAnthology.exe'
            receipt = exe.with_suffix('.build.json')
            exe.write_bytes(b'previous build')
            receipt.write_bytes(b'previous receipt')
            with redirect_stderr(io.StringIO()), self.assertRaises(subprocess.CalledProcessError):
                build.run_build([sys.executable, '-c', 'raise SystemExit(1)'], {}, exe)
            self.assertFalse(exe.exists())
            self.assertFalse(receipt.exists())
            backup, = Path(tmp).glob('unverified-*')
            self.assertEqual((backup / exe.name).read_bytes(), b'previous build')
            self.assertEqual((backup / receipt.name).read_bytes(), b'previous receipt')


if __name__ == '__main__':
    unittest.main()
