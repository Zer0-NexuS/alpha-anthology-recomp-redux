#!/usr/bin/env python3
"""Replace MAX's shared save warning with its original bitmap letterforms."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "third_party/SFA3MAX_PSP_Mapping/tools"))
from assets import decode_bank, encode_tile, read_pac, write_pac

ORIGINAL_SHA256 = "1de6c04fb0fdd7a57b4a68e86f60178665711a910d95189e6f3123d75b74abf8"
FRAME, GRAPHICS = 0x0100001C, 0x0200001C
TARGETS = [10, 11, 12, 13, 16, 41, 42, 79]
LINES = ["Please do not turn off your system while",
         "the save access indicator is blinking."]
WARNING = " ".join(LINES)


def pixels(layout, tiles, index):
    offset, width, height, px, py, flags = struct.unpack_from("<IBBhhh", layout, index * 12)
    image = [bytearray(width * 16) for _ in range(height * 16)]
    for row in range(height):
        for col in range(width):
            attribute = layout[offset]
            offset += 1
            if attribute == 255:
                continue
            if attribute != 0:
                raise ValueError("Unexpected text-cell attributes")
            code, = struct.unpack_from("<H", layout, offset)
            offset += 2
            tile = tiles[code - 0x2000]
            for y in range(16):
                for x in range(16):
                    image[row * 16 + y][col * 16 + x] = (tile[(y * 16 + x) // 2] >> (4 * (x & 1))) & 15
    return image


def glyph(image, x, row):
    return bytes(image[row * 16 + y][x + xx] for y in range(16) for xx in range(8))


def original_glyphs(image):
    # The source trademark spans two character cells. These prefixes avoid it.
    chars = {}
    for row, text in enumerate(["Saving...", "Please do not turn off the PSP",
                                "the Memory Stick Duo", "Stick Duo"]):
        for col, char in enumerate(text):
            shape = glyph(image, col * 8, row)
            if char in chars and chars[char] != shape:
                raise ValueError("Original repeated glyphs do not agree: " + char)
            chars[char] = shape
    # Locate the two remaining letters from whole words, matching every known
    # neighbor exactly instead of guessing positions after the trademark.
    for row, word, missing in [(3, "blinking.", "b"), (2, "while", "w")]:
        matches = [x for x in range(len(image[0]) - len(word) * 8 + 1)
                   if all(glyph(image, x + i * 8, row) == chars[c]
                          for i, c in enumerate(word) if c in chars)]
        if len(matches) != 1:
            raise ValueError("Ambiguous original glyph word: " + word)
        chars[missing] = glyph(image, matches[0] + word.index(missing) * 8, row)
    if set(WARNING) - chars.keys():
        raise ValueError("Replacement requires an unavailable original glyph")
    return chars


def pack_tile(image, col, row):
    out = bytearray(128)
    for y in range(16):
        for x in range(16):
            out[(y * 16 + x) // 2] |= image[row * 16 + y][col * 16 + x] << (4 * (x & 1))
    return bytes(out)


def frame_cells(layout, index):
    offset, width, height = struct.unpack_from("<IBB", layout, index * 12)
    for row in range(height):
        for col in range(width):
            attr = layout[offset]
            offset += 1
            if attr == 255:
                yield row, col, None, offset
            else:
                code, = struct.unpack_from("<H", layout, offset)
                offset += 2
                yield row, col, code - 0x2000, offset


def fixed_bank(tiles, size):
    # Keep the original resource size and tile count. The original game's
    # asset tables retain those bounds. Streams remain ordered, without aliases.
    table = bytearray(len(tiles) * 4)
    streams = bytearray()
    for index, tile in enumerate(tiles):
        struct.pack_into("<I", table, index * 4, len(table) + len(streams))
        streams.extend(encode_tile(tile))
    data = table + streams
    if len(data) > size:
        raise ValueError("Warning graphics exceed the original resource capacity")
    return bytes(data) + bytes(size - len(data))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=ROOT / "build/runtime/max/files/disc/PSP_GAME/USRDIR/usa/data/memory_u.pac")
    parser.add_argument("--install", action="store_true")
    args = parser.parse_args()
    cache = ROOT / "cache/psp/ui"
    cache.mkdir(parents=True, exist_ok=True)
    original = cache / "memory_u.original.pac"
    if not original.exists():
        source_bytes = args.source.read_bytes()
        if hashlib.sha256(source_bytes).hexdigest() != ORIGINAL_SHA256:
            raise ValueError("Original warning PAC checksum mismatch")
        original.write_bytes(source_bytes)
    if hashlib.sha256(original.read_bytes()).hexdigest() != ORIGINAL_SHA256:
        raise ValueError("Cached original warning PAC checksum mismatch")
    entries = read_pac(original)
    resources = dict(entries)
    old_layout = resources[FRAME]
    old_tiles = decode_bank(resources[GRAPHICS])
    chars = original_glyphs(pixels(old_layout, old_tiles, 10))
    layout = bytearray(old_layout)
    tiles = list(old_tiles)
    tile_index = {tile: index for index, tile in enumerate(tiles)}
    expected = {}
    for index in TARGETS:
        _, width, height, px, py, flags = struct.unpack_from("<IBBhhh", old_layout, index * 12)
        if height != 4 or any(len(line) * 8 > width * 16 for line in LINES):
            raise ValueError("Warning does not fit the original message panel")
        image = pixels(old_layout, old_tiles, index)
        status = bytes().join(image[:16])
        for row in range(16, height * 16):
            image[row][:] = bytes(width * 16)
        for row, text in enumerate(LINES, 1):
            for col, char in enumerate(text):
                shape = chars[char]
                for y in range(16):
                    image[row * 16 + y][col * 8:col * 8 + 8] = shape[y * 8:y * 8 + 8]
        if bytes().join(image[:16]) != status:
            raise ValueError("Status heading changed")
        expected[index] = image
    # Reuse slots no remaining message needs, so compiled resource bounds,
    # member offsets and allocation sizes all remain exactly the originals.
    used = set()
    for index in range(struct.unpack_from("<I", old_layout)[0] // 12):
        for row, col, tile, end in frame_cells(old_layout, index):
            if (index not in TARGETS or row == 0) and tile is not None and 0 <= tile < len(old_tiles):
                used.add(tile)
    new_shapes = set()
    for image in expected.values():
        for row in range(len(image) // 16):
            for col in range(len(image[0]) // 16):
                tile = pack_tile(image, col, row)
                if not any(tile):
                    continue
                if tile in tile_index:
                    used.add(tile_index[tile])
                else:
                    new_shapes.add(tile)
    free = [index for index in range(len(tiles)) if index not in used]
    if len(new_shapes) > len(free):
        raise ValueError("Warning requires more original tile slots than are available")
    replaced = {}
    for tile, index in zip(sorted(new_shapes), free):
        tiles[index] = tile
        tile_index[tile] = index
        replaced[index] = hashlib.sha256(tile).hexdigest()
    for index, image in expected.items():
        offset, width, height = struct.unpack_from("<IBB", old_layout, index * 12)
        end = list(frame_cells(old_layout, index))[-1][3]
        cells = bytearray()
        for row in range(height):
            for col in range(width):
                tile = pack_tile(image, col, row)
                if not any(tile):
                    cells.append(255)
                    continue
                cells.extend(struct.pack("<BH", 0, 0x2000 + tile_index[tile]))
        if len(cells) > end - offset:
            raise ValueError("Warning exceeds its original frame-cell space")
        layout[offset:end] = cells + bytes([255]) * (end - offset - len(cells))
    resources[FRAME] = bytes(layout)
    resources[GRAPHICS] = fixed_bank(tiles, len(resources[GRAPHICS]))
    if decode_bank(resources[GRAPHICS]) != tiles:
        raise ValueError("Tile codec round trip changed")
    for index, image in expected.items():
        if pixels(resources[FRAME], tiles, index) != image:
            raise ValueError("New warning frame differs from its exact glyph layout")
        if resources[FRAME][index * 12 + 4:index * 12 + 12] != old_layout[index * 12 + 4:index * 12 + 12]:
            raise ValueError("Message dimensions or pivot changed")
    # Every frame header and every unrelated cell stream remain byte-identical.
    for index in range(struct.unpack_from("<I", old_layout)[0] // 12):
        if index not in TARGETS and resources[FRAME][index * 12:index * 12 + 12] != old_layout[index * 12:index * 12 + 12]:
            raise ValueError("Another message frame changed")
        if index not in TARGETS:
            offset, = struct.unpack_from("<I", old_layout, index * 12)
            end = list(frame_cells(old_layout, index))[-1][3]
            if resources[FRAME][offset:end] != old_layout[offset:end]:
                raise ValueError("Another message cell stream changed")
    if any(len(resources[tag]) != len(data) for tag, data in entries):
        raise ValueError("A resource size changed")
    output = cache / "memory_u.pac"
    write_pac(output, [(tag, resources[tag]) for tag, _ in entries])
    if args.install:
        shutil.copy2(output, args.source)
    report = {"original_sha256": ORIGINAL_SHA256,
              "patched_sha256": hashlib.sha256(output.read_bytes()).hexdigest(),
              "warning": WARNING, "lines": LINES, "frames": TARGETS,
              "original_tiles": len(old_tiles), "patched_tiles": len(tiles),
              "replaced_unused_tiles": replaced, "resource_sizes_preserved": True,
              "original_letters_only": True, "status_headings_preserved": True,
              "dimensions_and_pivots_preserved": True,
              "other_frame_headers_preserved": 83 - len(TARGETS),
              "bytes": output.stat().st_size}
    (cache / "warning_patch.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
