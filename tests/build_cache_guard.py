"""Exercise restored timestamps, tampered objects and stale embedded shaders."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
import importlib.util
import shlex

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import build_cache_guard as guard
import precompile_max_shaders as shaders


class BuildReliability(unittest.TestCase):
    def fresh_guard(self):
        spec=importlib.util.spec_from_file_location('isolated_build_guard',ROOT/'tools/build_cache_guard.py')
        module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module);return module

    def fake_llvm_wrapper(self,folder):
        p=Path(folder);cfg=p/'target.cfg';common=p/'common.cfg';backend=p/'clang';wrapper=p/'clang-target-wrapper.sh'
        cfg.write_text('@common.cfg\n');common.write_text('-DVALUE=1\n')
        backend.write_text("#!/bin/sh\nprintf '%s\\n' 'clang version constant-test-version' "+shlex.quote('Configuration file: '+str(cfg))+"\n")
        wrapper.write_text('#!/bin/sh\nDIR="$(dirname "$0")"\nCLANG="$DIR/clang"\nexec "$CLANG" "$@"\n')
        backend.chmod(0o755);wrapper.chmod(0o755);return wrapper,backend,cfg,common

    def test_llvm_actual_backend_change_with_same_version_and_restored_time(self):
        with tempfile.TemporaryDirectory()as folder:
            wrapper,backend,cfg,common=self.fake_llvm_wrapper(folder);g=self.fresh_guard();identity=g.compiler_identity(wrapper)
            source=Path(folder)/'main.c';obj=Path(folder)/'main.o';source.write_text('int value;\n');obj.write_bytes(b'object-for-cache-integrity-test')
            key=hashlib.sha256(identity+source.read_bytes()).hexdigest();g.record_object(obj,key,source)
            self.assertTrue(g.reusable_object(obj,key))
            times=backend.stat();backend.write_text(backend.read_text()+'# different actual compiler bytes\n');os.utime(backend,ns=(times.st_atime_ns,times.st_mtime_ns))
            self.assertFalse(g.reusable_object(obj,key))
            with self.assertRaisesRegex(ValueError,'Compiler inputs changed'):g.compiler_identity(wrapper)
            self.assertNotEqual(identity,self.fresh_guard().compiler_identity(wrapper))

    def test_nested_clang_configuration_bytes_are_inputs(self):
        with tempfile.TemporaryDirectory()as folder:
            wrapper,backend,cfg,common=self.fake_llvm_wrapper(folder);g=self.fresh_guard();identity=g.compiler_identity(wrapper)
            paths={r['path']for r in json.loads(identity)['toolchain_inputs']}
            self.assertTrue({str(backend),str(cfg),str(common)}<=paths)
            times=common.stat();common.write_text('-DVALUE=9\n');os.utime(common,ns=(times.st_atime_ns,times.st_mtime_ns))
            self.assertNotEqual(identity,self.fresh_guard().compiler_identity(wrapper))

    def test_legacy_driver_only_receipt_is_rejected(self):
        with tempfile.TemporaryDirectory()as folder:
            p=Path(folder);source=p/'main.c';obj=p/'main.o';dep=p/'main.d';exe=p/'player';g=self.fresh_guard();g.compiler_identity('cc')
            source.write_text('int main(void){return 0;}\n');subprocess.run(['cc','-MMD','-MF',str(dep),'-c',str(source),'-o',str(obj)],check=True);g.record_object(obj,'checked',source,dep)
            command=['cc',str(obj),'-o',str(exe)];g.record_link(exe,'cc',command,[obj]);g.verify_link(exe)
            receipt=exe.with_suffix('.build.json');record=json.loads(receipt.read_text());self.assertTrue(record['link_driver_inputs'])
            record.pop('link_inputs_verified');receipt.write_text(json.dumps(record))
            with self.assertRaisesRegex(ValueError,'Legacy link receipt'):g.verify_link(exe)

    def test_object_and_executable_receipts_cannot_share_a_path(self):
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder)
            source, obj, dep, exe = [p / n for n in ['main.c', 'main.o', 'main.d', 'main']]
            source.write_text('int main(void){return 0;}\n')
            guard.compiler_identity('cc')
            subprocess.run(['cc', '-MMD', '-MF', str(dep), '-c', str(source), '-o', str(obj)], check=True)
            guard.record_object(obj, 'checked-input', source, dep)
            original_receipt = guard.object_record_path(obj).read_bytes()
            command = ['cc', str(obj), '-o', str(exe)]
            subprocess.run(command, check=True)
            with self.assertRaisesRegex(ValueError, 'depend on itself'):
                guard.record_link(exe, 'cc', command, [obj])
            self.assertEqual(guard.object_record_path(obj).read_bytes(), original_receipt)
            self.assertTrue(guard.reusable_object(obj, 'checked-input'))
            safe_exe = p / 'separate-player'
            command = ['cc', str(obj), '-o', str(safe_exe)]
            subprocess.run(command, check=True)
            guard.record_link(safe_exe, 'cc', command, [obj])
            guard.verify_link(safe_exe)

    def test_object_headers_flags_and_link_inputs(self):
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder)
            source, header, obj, dep = [p / n for n in ['main.c', 'value.h', 'main.o', 'main.d']]
            header.write_text('#define VALUE 7\n')
            source.write_text('#include "value.h"\nint main(void){return VALUE;}\n')
            identity = guard.compiler_identity('cc')
            def key():
                return hashlib.sha256(identity + b'-O1' + source.read_bytes() + header.read_bytes()).hexdigest()
            self.assertFalse(guard.reusable_object(obj, key()))
            before = guard.file_records([source, header])
            subprocess.run(['cc', '-O1', '-MMD', '-MF', str(dep), '-c', str(source), '-o', str(obj)], check=True)
            guard.record_object(obj, key(), source, dep, before)
            self.assertTrue(guard.reusable_object(obj, key()))
            self.assertFalse(guard.reusable_object(obj, key() + '-changed-flags'))
            times = header.stat()
            old_key = key()
            header.write_text('#define VALUE 9\n')
            os.utime(header, ns=(times.st_atime_ns, times.st_mtime_ns))
            self.assertFalse(guard.reusable_object(obj, old_key))
            self.assertFalse(guard.reusable_object(obj, key()))
            subprocess.run(['cc', '-O1', '-MMD', '-MF', str(dep), '-c', str(source), '-o', str(obj)], check=True)
            guard.record_object(obj, key(), source, dep)
            original_obj = obj.read_bytes()
            obj.write_bytes(original_obj[:-1] + bytes([original_obj[-1] ^ 1]))
            self.assertFalse(guard.reusable_object(obj, key()))
            obj.write_bytes(original_obj)
            library = p / 'linked-resource.dat'
            library.write_bytes(b'original linked input')
            exe = p / 'check'
            command = ['cc', str(obj), '-o', str(exe)]
            subprocess.run(command, check=True)
            guard.record_link(exe, 'cc', command, [obj], [library])
            self.assertEqual(subprocess.run([str(exe)]).returncode, 9)
            guard.verify_link(exe)
            library.write_bytes(b'changed linked input')
            with self.assertRaises(ValueError):
                guard.verify_link(exe)
            dep.unlink()
            self.assertFalse(guard.reusable_object(obj, key()))

    def test_changed_input_during_compilation_is_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder)
            source, obj = p / 'main.c', p / 'main.o'
            source.write_text('int value;\n')
            before = guard.file_records([source])
            obj.write_bytes(b'compiled with previous source')
            source.write_text('long value;\n')
            with self.assertRaises(ValueError):
                guard.record_object(obj, 'key', source, before=before)
            self.assertFalse(obj.exists())

    def test_legacy_stamp_cannot_authorize_a_restored_object(self):
        with tempfile.TemporaryDirectory() as folder:
            obj = Path(folder) / 'main.o'
            obj.write_bytes(b'old object')
            obj.with_suffix('.sha256').write_text('same-current-source-key')
            self.assertFalse(guard.reusable_object(obj, 'same-current-source-key'))

    def test_stale_embedded_shader_is_rejected_without_timestamp_help(self):
        original_root, original_argv = shaders.ROOT, sys.argv
        try:
            with tempfile.TemporaryDirectory() as folder:
                p = Path(folder)
                for sub in ['cache/max/shaders', 'src/max/shaders']:
                    shutil.copytree(ROOT / sub, p / sub)
                shaders.ROOT = p
                sys.argv = ['precompile_max_shaders.py', '--check']
                shaders.main()
                header = p / 'src/max/shaders/precompiled.h'
                times = header.stat()
                header.write_text(header.read_text().replace('0x44,', '0x45,', 1))
                os.utime(header, ns=(times.st_atime_ns, times.st_mtime_ns))
                with self.assertRaisesRegex(ValueError, 'stale'):
                    shaders.main()
        finally:
            shaders.ROOT, sys.argv = original_root, original_argv


if __name__ == '__main__':
    unittest.main()
