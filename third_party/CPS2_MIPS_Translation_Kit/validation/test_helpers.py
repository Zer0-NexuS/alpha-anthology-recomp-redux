"""Behavioral checks for the new support utilities; no game-ROM testing."""
from copy import deepcopy
from decimal import Decimal
from fractions import Fraction
import hashlib
import importlib.util
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
import warnings
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def module(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / "scripts" / (name + ".py"))
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


fixed = module("float_to_fixed")
registers = module("generate_register_map")
roms = module("rom_audit")


class FixedPointTests(unittest.TestCase):
    def conversion(self, value, width=32, frac=16, signed=True, mode="nearest-even", overflow="error"):
        return fixed.convert(Decimal(value), width, frac, signed, mode, overflow)

    def test_known_positive_and_negative_words(self):
        positive = self.conversion("1.5")
        negative = self.conversion("-2.25")
        self.assertEqual(positive["hex"], "0x00018000")
        self.assertEqual(positive["big_endian_hex"], "00018000")
        self.assertEqual(negative["hex"], "0xFFFDC000")
        self.assertEqual(negative["big_endian_hex"], "FFFDC000")
        self.assertEqual(Decimal(negative["error"]), 0)

    def test_rounding_both_signs_and_even_ties(self):
        expected = {
            "nearest-even": [0, 2, 2, 0, -2, -2],
            "toward-zero": [0, 1, 2, 0, -1, -2],
            "floor": [0, 1, 2, -1, -2, -3],
            "ceil": [1, 2, 3, 0, -1, -2]
        }
        values = [Fraction(1, 2), Fraction(3, 2), Fraction(5, 2),
                  Fraction(-1, 2), Fraction(-3, 2), Fraction(-5, 2)]
        for mode, results in expected.items():
            self.assertEqual([fixed.round_fraction(value, mode) for value in values], results)

    def test_signed_extrema_and_overflow(self):
        self.assertEqual(self.conversion("-128", 16, 8)["hex"], "0x8000")
        self.assertEqual(self.conversion("127.99609375", 16, 8)["hex"], "0x7FFF")
        with self.assertRaises(ValueError):
            self.conversion("128", 16, 8)
        with self.assertRaises(ValueError):
            self.conversion("-128.00390625", 16, 8)

    def test_unsigned_fraction_and_limits(self):
        self.assertEqual(self.conversion("0.5", 16, 16, False)["hex"], "0x8000")
        with self.assertRaises(ValueError):
            self.conversion("1", 16, 16, False)
        with self.assertRaises(ValueError):
            self.conversion("-1", 16, 16, False)

    def test_explicit_saturation(self):
        positive = self.conversion("1000", 8, 0, overflow="saturate")
        negative = self.conversion("-1000", 8, 0, overflow="saturate")
        self.assertEqual((positive["raw_integer"], negative["raw_integer"]), (127, -128))
        self.assertTrue(positive["saturated"] and negative["saturated"])

    def test_nonfinite_and_invalid_formats(self):
        for value in ("NaN", "Infinity", "-Infinity"):
            with self.assertRaises(ValueError):
                self.conversion(value)
        for width, frac in ((12, 4), (16, -1), (16, 16)):
            with self.assertRaises(ValueError):
                self.conversion("1", width, frac)

    def test_exact_error_for_long_decimal(self):
        value = "0." + "0" * 100 + "1"
        report = self.conversion(value)
        self.assertEqual(report["raw_integer"], 0)
        self.assertEqual(Decimal(report["error"]), -Decimal(value))

    def test_binary32_cli_and_big_endian_output(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            donor = path / "values.bin"
            donor.write_bytes(struct.pack("<3f", 1.5, -2.25, 0.1))
            output = path / "converted.bin"
            command = [sys.executable, str(ROOT / "scripts/float_to_fixed.py"),
                       "--input-f32", str(donor), "--input-endian", "little",
                       "--width", "32", "--frac-bits", "16", "--format", "bin",
                       "--output", str(output)]
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(output.read_bytes(), bytes.fromhex("00018000FFFDC0000000199A"))
            donor.write_bytes(b"abc")
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)
            self.assertEqual(output.read_bytes(), bytes.fromhex("00018000FFFDC0000000199A"))


class RegisterTests(unittest.TestCase):
    def setUp(self):
        self.profile = json.loads((ROOT / "profiles/upper_register_reference.json").read_text())

    def test_reference_addresses_and_scope(self):
        text = registers.generate(self.profile)
        self.assertIn("`A7` | `0x7000111C`", text)
        self.assertIn("`D7` | `0x70001140`", text)
        self.assertIn("`result` | `0x70001150`", text)
        self.assertIn("not physical CPS2", text)
        self.assertEqual(len([row for row in text.splitlines() if row.startswith("| `")]), 19)

    def test_optional_hash_verification(self):
        with tempfile.TemporaryDirectory() as directory:
            donor = Path(directory) / "module.bin"
            donor.write_bytes(b"synthetic module")
            profile = deepcopy(self.profile)
            profile["source"]["sha256"] = hashlib.sha256(donor.read_bytes()).hexdigest()
            self.assertIn("SHA-256 matches", registers.generate(profile, donor))
            donor.write_bytes(b"wrong module")
            with self.assertRaises(ValueError):
                registers.generate(profile, donor)

    def test_duplicate_register_storage_rejected(self):
        self.profile["register_state"]["scalars"][0]["address"] = "0x70001100"
        with self.assertRaises(ValueError):
            registers.generate(self.profile)

    def test_profile_cli(self):
        result = subprocess.run([sys.executable, str(ROOT / "scripts/generate_register_map.py"),
                                 str(ROOT / "profiles/upper_register_reference.json")],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("SOURCE_REFERENCE_ONLY", result.stdout)


class ZipAuditTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.path = Path(self.directory.name) / "rom.zip"
        with zipfile.ZipFile(self.path, "w", compression=zipfile.ZIP_STORED) as archive:
            archive.writestr("example.bin", b"ABCD")
        self.manifest = {"schema_version": 1, "exact_member_set": True,
                         "chip_byte_budgets": {"maincpu": 4},
                         "members": [{"name": "example.bin", "size_bytes": 4,
                                      "region": "maincpu", "sha256": hashlib.sha256(b"ABCD").hexdigest()}]}

    def test_integrity_and_explicit_manifest(self):
        report = roms.audit(self.path, self.manifest)
        self.assertEqual(report["status"], "PASS_WITHIN_SCOPE")
        self.assertEqual(report["chip_byte_totals"], {"maincpu": 4})
        self.assertEqual(report["scope"], "ZIP_AND_CHIP_INVENTORY_ONLY")

    def test_hash_size_and_budget_failures(self):
        for field, value in (("size_bytes", 3), ("sha256", "0" * 64)):
            manifest = deepcopy(self.manifest)
            manifest["members"][0][field] = value
            self.assertEqual(roms.audit(self.path, manifest)["status"], "FAILED")
        self.manifest["chip_byte_budgets"]["maincpu"] = 3
        self.assertIn("Chip bytes exceed", " ".join(roms.audit(self.path, self.manifest)["errors"]))

    def test_duplicate_members_are_not_accepted(self):
        with warnings.catch_warnings():
            warnings.simplefilter("ignore", UserWarning)
            with zipfile.ZipFile(self.path, "a") as archive:
                archive.writestr("example.bin", b"ABCD")
        self.assertEqual(roms.audit(self.path)["status"], "FAILED")

    def test_corrupt_payload_is_detected(self):
        content = bytearray(self.path.read_bytes())
        content[content.index(b"ABCD")] ^= 1
        self.path.write_bytes(content)
        self.assertEqual(roms.audit(self.path)["status"], "FAILED")

    def test_unexpected_member_and_cli_exit_status(self):
        with zipfile.ZipFile(self.path, "a") as archive:
            archive.writestr("unlisted.bin", b"extra")
        manifest = Path(self.directory.name) / "manifest.json"
        manifest.write_text(json.dumps(self.manifest))
        result = subprocess.run([sys.executable, str(ROOT / "scripts/rom_audit.py"), str(self.path),
                                 "--manifest", str(manifest)], capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn("Unexpected member", result.stdout)


if __name__ == "__main__":
    unittest.main(verbosity=2)
