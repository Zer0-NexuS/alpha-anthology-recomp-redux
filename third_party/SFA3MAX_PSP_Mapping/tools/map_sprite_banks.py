#!/usr/bin/env python3
"""Index the USA PSP MAX player sprite banks and the three verified Ryu frames."""

import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import struct

from assets import decode_bank
from inspect_iso import Iso, SECTOR, bounded, pac_members


DATA_PATH = PurePosixPath("/PSP_GAME/USRDIR/usa/data")
BANK_NAME = re.compile(r"pl([0-9a-f]{2})_u\.pac")
FRAME_TAG, TILE_TAG, PALETTE_TAG = 0x100000, 0x200000, 0x400000
RESOURCE_NAMES = {
    FRAME_TAG: "frame_layout",
    TILE_TAG: "sprite_tile_bank",
    PALETTE_TAG: "palettes",
}


def map_ryu_idle_frames(data, tile_count):
    frames = []
    for frame_number in range(3):
        header_offset = frame_number * 12
        cell_offset, width, height, pivot_x, pivot_y = struct.unpack_from(
            "<IBBhh", data, header_offset
        )
        offset = cell_offset
        cells = []
        for row in range(height):
            for column in range(width):
                attribute = bounded(data, offset, 1)[0]
                offset += 1
                if attribute == 0xFF:
                    continue
                code, = struct.unpack_from("<H", data, offset)
                offset += 2
                if attribute != 0 or not 0x2000 <= code < 0x4000:
                    raise ValueError(f"unsupported Ryu frame cell at {offset - 3:#x}")
                first_tile = (code - 0x2000) * 4
                if first_tile + 4 > tile_count:
                    raise ValueError(f"Ryu frame cell points outside tile bank: {code:#x}")
                cells.append({
                    "row": row,
                    "column": column,
                    "cell_code": f"0x{code:04x}",
                    "tile_indices": list(range(first_tile, first_tile + 4)),
                })
        frames.append({
            "frame_index": frame_number,
            "header_offset": header_offset,
            "cell_data_offset": cell_offset,
            "cell_data_end_exclusive": offset,
            "width_in_cells": width,
            "height_in_cells": height,
            "pivot_x": pivot_x,
            "pivot_y": pivot_y,
            "occupied_cells": cells,
        })
    return frames


def map_bank(iso, entry, bank_id):
    iso_offset = entry["lba"] * SECTOR
    raw = iso.read(iso_offset, entry["size"])
    directory = {int(member["tag"], 16): member for member in pac_members(raw)}
    records = {}
    payloads = {}
    for tag, name in RESOURCE_NAMES.items():
        record = directory[tag]
        records[name] = {key: value for key, value in record.items() if key != "magic_hex"}
        records[name]["iso_byte_offset"] = iso_offset + record["offset"]
        payloads[tag] = bounded(raw, record["offset"], record["size"])

    tiles = decode_bank(payloads[TILE_TAG])
    palette_bytes = len(payloads[PALETTE_TAG])
    if palette_bytes % 32:
        raise ValueError(f"incomplete PAL4 palette in {entry['path']}")
    bank = {
        "bank_id": f"0x{bank_id}",
        "path": entry["path"],
        "lba": entry["lba"],
        "size": entry["size"],
        "sha256": hashlib.sha256(raw).hexdigest(),
        "tile_references": len(tiles),
        "unique_tiles": len(set(tiles)),
        "palettes_of_16_colors": palette_bytes // 32,
        "resources": records,
    }
    if bank_id == "00":
        bank["ryu_idle_frames"] = map_ryu_idle_frames(payloads[FRAME_TAG], len(tiles))
    return bank


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()

    with args.iso.open("rb") as source:
        source_sha256 = hashlib.file_digest(source, "sha256").hexdigest()
    iso = Iso(args.iso)
    banks = []
    try:
        for entry in sorted(iso.entries, key=lambda item: item["path"]):
            path = PurePosixPath(entry["path"])
            match = BANK_NAME.fullmatch(path.name)
            if entry["directory"] or path.parent != DATA_PATH or match is None:
                continue
            banks.append(map_bank(iso, entry, match[1]))
    finally:
        iso.fp.close()

    if not banks:
        raise ValueError("No USA PSP MAX sprite banks found in the ISO")
    result = {
        "iso_sha256": source_sha256,
        "bank_count": len(banks),
        "decoded_tile_references": sum(bank["tile_references"] for bank in banks),
        "tile_order_in_ryu_cells": ["top-left", "bottom-left", "top-right", "bottom-right"],
        "banks": banks,
    }
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"Mapped {len(banks)} banks and {result['decoded_tile_references']:,} tile references.")


if __name__ == "__main__":
    main()
