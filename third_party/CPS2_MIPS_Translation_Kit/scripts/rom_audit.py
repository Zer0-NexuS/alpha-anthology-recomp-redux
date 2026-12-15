#!/usr/bin/env python3
"""Read every ROM ZIP member, then compare optional explicit chip expectations.

This checks ZIP integrity, member bytes and physical chip-byte budgets. It
does not validate CPS2 banking, sprite references, code behavior or hardware.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import zipfile
import zlib


def sha256(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()


def audit(path, manifest=None):
    errors = []
    records = []
    with zipfile.ZipFile(path) as archive:
        members = [item for item in archive.infolist() if not item.is_dir()]
        for name, count in Counter(item.filename for item in members).items():
            if count > 1:
                errors.append(f"Duplicate member name: {name}")
        for item in members:
            checksum = hashlib.sha256()
            crc = 0
            size = 0
            try:
                with archive.open(item) as stream:
                    for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                        checksum.update(chunk)
                        crc = zlib.crc32(chunk, crc)
                        size += len(chunk)
                if size != item.file_size or crc & 0xFFFFFFFF != item.CRC:
                    raise ValueError("ZIP header size or CRC mismatch")
                records.append({"name": item.filename, "size_bytes": size,
                                "crc32": f"{crc & 0xFFFFFFFF:08x}",
                                "sha256": checksum.hexdigest()})
            except (RuntimeError, ValueError, OSError, zipfile.BadZipFile, EOFError, zlib.error, NotImplementedError) as error:
                errors.append(f"Cannot fully read {item.filename}: {error}")
    totals = {}
    if manifest is not None:
        if manifest.get("schema_version") != 1:
            raise ValueError("Expected manifest schema_version 1")
        expected = manifest["members"]
        expected_names = [item["name"] for item in expected]
        if len(set(expected_names)) != len(expected_names):
            raise ValueError("Duplicate member names in manifest")
        actual = {item["name"]: item for item in records}
        for item in expected:
            name = item["name"]
            if name not in actual:
                errors.append(f"Missing or unreadable required member: {name}")
                continue
            if actual[name]["size_bytes"] != item["size_bytes"]:
                errors.append(f"Member size mismatch: {name}")
            for field in ("sha256", "crc32"):
                if field in item and actual[name][field].lower() != item[field].lower():
                    errors.append(f"Member {field} mismatch: {name}")
            region = item.get("region")
            if region:
                totals[region] = totals.get(region, 0) + actual[name]["size_bytes"]
        if manifest.get("exact_member_set", True):
            for name in sorted(set(actual) - set(expected_names)):
                errors.append(f"Unexpected member: {name}")
        for region, limit in manifest.get("chip_byte_budgets", {}).items():
            if not isinstance(limit, int) or isinstance(limit, bool) or limit < 0:
                raise ValueError("Chip-byte budgets must be nonnegative integers")
            if totals.get(region, 0) > limit:
                errors.append(f"Chip bytes exceed the explicit budget: {region}")
    return {
        "scope": "ZIP_AND_CHIP_INVENTORY_ONLY",
        "status": "PASS_WITHIN_SCOPE" if not errors else "FAILED",
        "archive_sha256": sha256(path), "manifest_supplied": manifest is not None,
        "member_count": len(records), "total_member_bytes": sum(item["size_bytes"] for item in records),
        "chip_byte_totals": totals, "members": records, "errors": errors,
        "not_checked": ["CPU behavior", "ROM load/interleave/mirror geometry", "Memory-map compatibility",
                        "Graphics or sound references", "Clock and frame timing", "Physical hardware"]
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom_zip", type=Path)
    parser.add_argument("--manifest", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    try:
        manifest = json.loads(args.manifest.read_text()) if args.manifest else None
        report = audit(args.rom_zip, manifest)
        result = json.dumps(report, indent=2) + "\n"
        if args.output:
            args.output.write_text(result, encoding="utf-8")
        else:
            print(result, end="")
        raise SystemExit(0 if not report["errors"] else 2)
    except (ValueError, KeyError, TypeError, OSError, zipfile.BadZipFile) as error:
        parser.exit(2, f"ROM audit failed: {error}\n")


if __name__ == "__main__":
    main()
