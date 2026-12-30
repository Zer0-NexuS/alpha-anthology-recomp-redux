"""Release blockers for the Windows collection."""

import json
from pathlib import Path
import sys
import shutil
import subprocess
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
from verify_release_visuals import verify_labels, BRANDED_PLAYERS, verify_visuals, target_gpu, required_layouts, capture_context
from package_rc123_developer import evidence_group, PREFIX
from collection_launcher import PLAYERS, launcher_bytes, verify_launcher


class ReleaseVisualGate(unittest.TestCase):
    def test_launcher_checks_every_current_player_and_keeps_media_restore(self):
        template = (b'@echo off\r\ncall :restore "game.chd" "disc-hash" "parts"\r\n'
                    b'call :digest "AlphaAnthology.exe" "' + b'0'*64 + b'"\r\n'
                    b'if errorlevel 1 goto incomplete\r\nstart "" "%~dp0AlphaAnthology.exe"\r\n')
        players = {name: format(index+1, '064x') for index, name in enumerate(PLAYERS)}
        result = launcher_bytes(template, players)
        verify_launcher(result, players)
        self.assertIn(b'call :restore "game.chd" "disc-hash" "parts"', result)
        self.assertIn(b'call :digest "AlphaMax.exe"', result)
        self.assertNotIn(b'0'*64, result)

    def test_launcher_rejects_old_or_duplicated_checks(self):
        players = {name: '1'*64 for name in PLAYERS}
        stale = b'call :digest "AlphaAnthology.exe" "'+b'0'*64+b'"\r\n'
        with self.assertRaisesRegex(ValueError, 'stale, missing or duplicated'):
            verify_launcher(stale, players)

    def test_max_is_an_explicit_current_replacement_component(self):
        from package_rc123_developer import REPLACED
        self.assertIn('AlphaMax.exe', REPLACED)

    def test_capture_cannot_be_relabelled_for_another_scenario(self):
        expected = ('max-psp', 'stage/13', '16:9', 'right', 'current-player', 'current-tree')
        fields = ('edition', 'scenario', 'aspect', 'position', 'player_sha256', 'source_tree')
        record = {'context': dict(zip(fields, expected)), 'frame': 6500}
        self.assertEqual(capture_context(record, *expected), expected)
        for field in fields:
            with self.subTest(field=field):
                old = {'context': {**record['context'], field: 'stale'}, 'frame': 6500}
                with self.assertRaisesRegex(ValueError, 'another player, source, stage, screen or aspect'):
                    capture_context(old, *expected)

    def test_capture_requires_a_real_runtime_frame(self):
        expected = ('gemfighter', 'stage/2', '4:3', 'left', 'current-player', 'current-tree')
        fields = ('edition', 'scenario', 'aspect', 'position', 'player_sha256', 'source_tree')
        for frame in (None, True, -1, '1200'):
            with self.subTest(frame=frame):
                with self.assertRaisesRegex(ValueError, 'actual runtime frame'):
                    capture_context({'context': dict(zip(fields, expected)), 'frame': frame}, *expected)

    def test_prior_alignment_fixes_are_in_the_required_scope(self):
        self.assertIn('arcade-map', required_layouts('alpha3'))
        self.assertTrue({'arcade-map', 'profile'} <= required_layouts('saturn-english'))
        self.assertIn('grass-transition', required_layouts('zero2alpha'))
        self.assertIn('versus', required_layouts('gemfighter'))

    @unittest.skipUnless(shutil.which('g++'), 'A C++ preprocessor is required')
    def test_main_and_publicity_labels_match_with_and_without_mix(self):
        root = Path(__file__).resolve().parents[1]
        for header, label in [('src/build_version.h', 'ALPHA_BETA_LABEL'),
                              ('src/publicity/build_version.h', 'ALPHA_PUBLICITY_LABEL')]:
            for macros in ([], ['-DALPHA_COLLECTION_SFZ3MIX']):
                with self.subTest(header=header, macros=macros):
                    output = subprocess.check_output(['g++', '-E', '-P', '-x', 'c++', *macros,
                        '-include', str(root/header), '-'], input=label+'\n', text=True)
                    self.assertEqual(output.strip(), '"v1.3"')

    def test_every_player_needs_the_current_label_only(self):
        from tempfile import TemporaryDirectory
        with TemporaryDirectory() as work:
            root = Path(work)
            title = 'Street Fighter Alpha Anthology v1.3'
            self.assertEqual(len(BRANDED_PLAYERS), 6)
            for i, name in enumerate(BRANDED_PLAYERS):
                (root/name).write_bytes(title.encode('utf-16le' if i % 2 else 'ascii'))
            self.assertEqual(verify_labels(root), 'v1.3')
            for name in BRANDED_PLAYERS:
                for encoding in ('ascii', 'utf-16le'):
                    stale = 'Street Fighter Alpha Anthology (RC1.2.3)'.encode(encoding)
                    (root/name).write_bytes(title.encode() + stale)
                    with self.assertRaisesRegex(ValueError, 'Conflicting'):
                        verify_labels(root)
                    (root/name).write_bytes(title.encode())

    def test_target_backend_matches_each_actual_player(self):
        self.assertTrue(target_gpu({'platform': 'Windows', 'renderer': 'Vulkan',
                                    'hardware_gpu': True}, 'AlphaPublicity.exe'))
        self.assertFalse(target_gpu({'platform': 'Windows', 'renderer': 'Direct3D11',
                                     'hardware_gpu': True}, 'AlphaPublicity.exe'))
        self.assertFalse(target_gpu({'platform': 'Windows', 'renderer': 'software',
                                     'hardware_gpu': False}, 'AlphaAnthology.exe'))

    def check_rejected(self, proof, message):
        with self.assertRaisesRegex(ValueError, message):
            verify_visuals(Path('/missing-install'), proof, Path('/missing-proof/checks.json'), 'tree')

    def test_native_host_pass_cannot_authorize_windows_release(self):
        self.check_rejected({'development_host': 'Linux', 'windows_gpu_execution': False,
                             'checks': {'all_native_replays': {'passed': True}}}, 'Windows players')

    def test_open_regression_cannot_be_overridden_by_windows_flag(self):
        self.check_rejected({'windows_gpu_execution': True, 'open_regressions': ['widescreen']},
                            'regressions remain open')

    def test_another_source_tree_cannot_reuse_the_audit(self):
        self.check_rejected({'windows_gpu_execution': True, 'open_regressions': [],
                             'source_tree': 'old-tree'}, 'another source tree')

    def test_missing_editions_are_rejected(self):
        self.check_rejected({'windows_gpu_execution': True, 'open_regressions': [],
                             'source_tree': 'tree', 'windows_visual_audit': {}}, 'omits an edition')

    def test_full_audit_gets_an_additional_bounded_archive(self):
        groups, remaining = {'baseline.zip': []}, {'baseline.zip': 100}
        group = evidence_group(groups, remaining, 102_000_000)
        self.assertEqual(group, PREFIX+'_Verification_01.zip')
        self.assertEqual(remaining[group], 1_000_000)
        self.assertEqual(remaining['baseline.zip'], 100)

    def test_large_clip_cannot_bypass_the_upload_limit(self):
        with self.assertRaisesRegex(ValueError, 'oversized verification clip'):
            evidence_group({}, {}, 103_000_001)


if __name__ == '__main__':
    unittest.main()
