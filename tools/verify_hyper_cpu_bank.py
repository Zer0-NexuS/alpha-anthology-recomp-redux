"""Verify the HYPER compatibility binary points to all four MAX AI scripts per fighter."""

import argparse
import hashlib
import json
import re
import struct
from pathlib import Path

SEGMENTS = ["sz3ud.03c", "sz3ud.04c", "sz3.05c", "sz3.06c",
            "sz3.07c", "sz3.08c", "sz3.09c", "sz3.10b"]
ARCHIVE_ORIGIN = 0xD68000
NATIVE_TABLES = [0x1BE6D4, 0x1BE8D4, 0x1BEAD4, 0x1BECD4]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("prep", type=Path)
    parser.add_argument("--slots", default="26,27,2d,2e")
    args = parser.parse_args()
    slots = [int(slot, 16) for slot in args.slots.split(",")]
    bank = (args.prep / "blocs/ext_d68000.bin").read_bytes()
    symbols = json.loads((args.prep / "symboles.json").read_text())["symboles"]
    journal = (args.candidate / "max_journal.txt").read_text()
    found = re.search(r"MAX CPU : (\d+) dispatch entries, (\d+) bytes at \$([0-9a-f]+)", journal)
    if found is None:
        raise ValueError("HYPER MAX CPU bank was not linked")
    entry_count, recorded_size = map(int, found.groups()[:2])
    tagged_origin = int(found[3], 16)
    data_file_base = 0x710000
    native_offset = (tagged_origin & 0xFFFFFF) - data_file_base
    extension = (args.candidate / f"ext_{data_file_base:x}.bin").read_bytes()
    assert native_offset >= 0
    assert extension[native_offset:native_offset + len(bank)] == bank
    assert recorded_size == len(bank)
    assert entry_count == len(slots) * len(NATIVE_TABLES)

    segments = [(args.candidate / "roms_ro9/sfa3ud" / f).read_bytes() for f in SEGMENTS]
    assert all(len(segment) == 0x80000 for segment in segments)
    program = b"".join(segments)
    rows = []
    for slot in slots:
        for table_id, table in enumerate(NATIVE_TABLES):
            expected = tagged_origin + symbols[f"IA_T{table_id}_{slot:02X}"] - ARCHIVE_ORIGIN
            low, high = struct.unpack_from("<HH", program, table + 4 * slot)
            assert low | (high << 16) == expected
            rows.append({"fighter_id": f"{slot:02x}", "table": table_id,
                         "script_address": f"{expected & 0xFFFFFF:06x}"})
    print(json.dumps({"byte_exact": True, "bytes": len(bank),
                      "bank_sha256": hashlib.sha256(bank).hexdigest(),
                      "dispatch_bindings": rows}, indent=2))


if __name__ == "__main__":
    main()
