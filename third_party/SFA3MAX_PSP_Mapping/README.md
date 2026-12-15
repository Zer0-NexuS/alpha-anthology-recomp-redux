# Street Fighter Alpha 3 MAX PSP asset mapping

This package documents the USA PSP disc `ULUS10062`, version `1.00`. The source image was named `sfa3m.iso` and is 246,808,576 bytes. Its SHA-256 is `e962cca46c958535aab9cd5126070cab92bee1b79c83ed9eab98bc86bbcd919f`.

## Files

| File | Contents |
| --- | --- |
| `reports/iso_summary.json` | Disc identity, image hash, and file counts from `PARAM.SFO` and the ISO inventory. |
| `reports/iso_files.json` | All 381 files with ISO path, logical block address, byte length, and SHA-256. This includes 51 `.at3` music files under `PSP_GAME/USRDIR/usa/bgm`. |
| `work/index/pac_manifest.json` | Generated locally by `inspect_iso.py` from your ISO. It indexes 313 PACs and 2,513 members by resource tag, offset, byte length, and SHA-256. The collection verifies the generated report against its pinned SHA-256. |
| `reports/sprite_banks.json` | All 42 player sprite banks, `pl00_u.pac` through `pl29_u.pac`. Includes tile and palette counts, PAC and ISO offsets for the three identified resources, and the tile indices and pivots for three Ryu idle frames. |
| `reports/pac_verification.json` | Original cross-check of the ISO extents, PAC member hashes, and C reader. |
| `reports/psp_executable.json` | `BOOT.BIN` hash, ELF sections, memory span, and NIDs and stub addresses for 181 PSP imports across 24 libraries. |
| `reports/relocation.json` and `reports/max_seeds.txt` | PRX base and entry addresses, relocation counts, and 10,201 relocated code-pointer seeds. |
| `tools/inspect_iso.py` | Python source for reading ISO extents, walking PAC directories, and indexing the PSP executable. |
| `src/pac.c`, `src/pac.h`, and `tools/verify_pac.py` | C reader and its Python verification harness. |
| `tools/assets.py` and `tools/map_sprite_banks.py` | Sprite tile decoder and the ISO-to-sprite-map generator. |
| `tools/prepare_module.py` | Recreates the PRX relocation report and address list from the matching `BOOT.BIN`. |
| `reference/psp_file_io/` | Historical `IoFileMgrForUser` path-mapping source and patch. In this host implementation, `disc0:/` and `umd0:/` resolve under the extracted ISO root. The source expects the `psprecomp` HLE runtime. |

## PAC format

All fields are little-endian. ISO extents and PAC payload alignment use `0x800`-byte sectors. The ISO byte position of a PAC member is `(lba * 0x800) + member.offset`, where `lba` comes from `iso_files.json` and `member.offset` comes from `pac_manifest.json`.

| Offset in PAC | Value |
| --- | --- |
| `0x000` | 32-bit member count, up to 255 in the supplied reader. |
| `0x004` | 32-bit padded payload byte count. |
| `0x008 + 8 × index` | 32-bit resource tag followed by a 32-bit unpadded member length. |
| `0x800` | First payload. Add each member's length rounded up to `0x800` to find the next payload. |

## Player sprite resources

| PAC tag | Verified interpretation |
| --- | --- |
| `0x00100000` | Frame layouts. The three mapped `pl00_u.pac` frames use entries 12 bytes apart with a 32-bit cell offset, 8-bit width and height in cells, and signed 16-bit X and Y pivots. |
| `0x00200000` | Compressed graphics from a little-endian 32-bit offset table. The first offset is also the table size. Every tile decodes to 128 bytes of row-major 16×16 PAL4 pixels, with the first pixel in the low nibble. |
| `0x00400000` | Little-endian ABGR1555 palette data. Each PAL4 palette is 16 colors and occupies 32 bytes. |

An offset table entry points to the start of its tile stream within the graphics resource. Flag bits are read least-significant bit first. A zero flag bit marks a literal byte. A set bit marks a token whose high nibble is the back-reference distance and low nibble is the copy count. A zero distance repeats the next byte `count + 1` times. The source handles the one padding byte allowed at the end of some streams.

In the three verified Ryu frames, cells are scanned in row order. An attribute byte of `0xff` marks an empty cell. A populated cell has attribute `0x00` followed by a 16-bit code. Each mapped code selects four 16×16 tiles starting at `(code - 0x2000) * 4`, ordered top-left, bottom-left, top-right, bottom-right.

The sprite report indexes graphics by their PAC bank IDs. The frame-cell example covers three Ryu idle frames. Full move, hitbox, story, background, and audio payload semantics remain unmapped in these files.

## Regenerate from the PSP ISO

Use Python 3.11 or later. On Windows, `py -3` can be used in place of `python3`.

```sh
python3 tools/inspect_iso.py /path/to/sfa3m.iso --out work/index
python3 tools/map_sprite_banks.py /path/to/sfa3m.iso --out work/sprite_banks.json
```

These commands write the JSON reports. The optional `--pspsdk /path/to/pspsdk` argument to `inspect_iso.py` resolves import names. The bundled executable report retains 169 names resolved with PSPSDK revision `ddf4596c8598c0bf2eb533022cbd2f51fe9ab307`.

For the original C verification harness, run these commands on Linux with a C compiler. The `--extract` step writes working copies from your ISO. The verifier refreshes `reports/pac_verification.json`.

```sh
make host
python3 tools/inspect_iso.py /path/to/sfa3m.iso --out work/index --extract work/extracted
python3 tools/verify_pac.py /path/to/sfa3m.iso work/extracted --reports work/index
python3 tools/prepare_module.py work/extracted/iso/PSP_GAME/SYSDIR/BOOT.BIN work/relocated
```

## Provenance and verification

The disc and PAC inventories, original verifier, and C reader are preserved from `SFA3MAX_DC_Checkpoint_01.zip`. The PSP file I/O source and relocation data come from `SFA3MAX_DC_Beta_Work_02.zip`. The codec comes from `SFA3MAX_DC_Work_03_Source_and_Checks.zip`. The PSP sprite map and its generator were made for this package from the original ISO, reusing that codec.

The supplied ISO reproduced the disc and PAC inventories byte for byte. The C reader matched all 2,513 PAC member hashes and rejected 5,026 out-of-range reads and four malformed archives. The sprite decoder read 664,488 tile references across all 42 player banks. The PSP boot import and section records, all 90,076 relocations, and the full seed list also matched their archived reports.
