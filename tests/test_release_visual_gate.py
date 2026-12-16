"""Release blockers for the RC 1.2.3 packaging bypass."""

import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
from verify_release_visuals import verify_visuals
from package_rc123_developer import evidence_group, PREFIX


class ReleaseVisualGate(unittest.TestCase):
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
