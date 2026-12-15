"""Recover the original Anthology native menu font, icons and backdrop."""

import hashlib
import json
from pathlib import Path
import struct

import numpy as np

from audit_anthology import mwo3_decode
from extract_ps2_reference import member
from recover_menu_assets import tim2_rgba
from verified_module import load_module

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / 'cache/menu/native-options'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def decode_menu_adpcm(data):
    """Decode the three retained one-shot UI clips, bit-exact to FFmpeg 7.1.6.

    Keep the unclipped history and truncate the signed predictor toward zero.
    The source banks end with a flag-7 silent termination block.
    """
    assert len(data) % 16 == 0
    coefficients = [(0, 0), (60, 0), (115, -52), (98, -55), (122, -60)]
    output = []
    previous, older = 0, 0
    for at in range(0, len(data), 16):
        predictor, shift, flags = data[at] >> 4, data[at] & 15, data[at + 1]
        assert predictor < len(coefficients) and shift <= 12 and flags in [0, 1, 7]
        if flags == 7:
            assert at + 16 == len(data)
            output.extend([0] * 28)
            continue
        for packed in data[at + 2:at + 16]:
            for nibble in [packed & 15, packed >> 4]:
                if nibble & 8:
                    nibble -= 16
                prediction = previous * coefficients[predictor][0] + older * coefficients[predictor][1]
                prediction = prediction // 64 if prediction >= 0 else -(-prediction // 64)
                value = ((nibble << 12) >> shift) + prediction
                output.append(max(-32768, min(32767, value)))
                older, previous = previous, value
    return struct.pack('<' + str(len(output)) + 'h', *output)


def main():
    OUTPUT.mkdir(exist_ok=True)
    records = json.loads((ROOT / 'evidence/anthology_afs_manifest.json').read_text())
    source = records[193]
    with (ROOT / 'cache/anthology/X_DATA.BIN').open('rb') as stream:
        stream.seek(source['offset'])
        encoded = stream.read(source['size'])
    assert sha(encoded) == source['sha256']
    ui = mwo3_decode(encoded)
    assert ui[:8] == b'MOMO\x02\0\0\0'
    assert sha(ui) == 'f1b8fec1e5a95c7fc10cec94c3ffbf501b90de7315101cf81d3d3e9e30cb85a5'
    reference = ROOT / 'cache/oracle/alpha2/original_state.p2s'
    original_memory = member(reference, 'eeMemory.bin')
    assert original_memory[0x1b9a000:0x1b9a000 + len(ui)] == ui
    assets = {}
    for index, name in enumerate(['icons.rgba', 'background.rgba']):
        offset, size = struct.unpack_from('<II', ui, 8 + index * 8)
        width, height, pixels = tim2_rgba(ui[offset:offset + size])
        assets[name] = b'AAMENU1\0' + struct.pack('<II', width, height) + pixels

    font = (ROOT / 'cache/anthology/system/SYSDATA.dec').read_bytes()
    assert sha(font) == '1a769f7bee9db37d90f72c001f28725d159a176d9900ff9510a69126be726805'
    packed = np.frombuffer(font, dtype=np.uint8).reshape(7808, 20, 5)
    coverage = ((packed[..., None] >> np.array([6, 4, 2, 0], dtype=np.uint8)) & 3)
    original_alpha = np.array([0, 42, 85, 128], dtype=np.uint16)
    coverage = ((original_alpha[coverage.reshape(7808, 20, 20)] * 255 + 64) // 128).astype(np.uint8)
    atlas = np.zeros((122 * 20, 64 * 20, 4), dtype=np.uint8)
    atlas[..., :3] = 255
    for index in range(7808):
        x, y = index % 64 * 20, index // 64 * 20
        atlas[y:y + 20, x:x + 20, 3] = coverage[index]
    assets['font.rgba'] = b'AAMENU1\0' + struct.pack('<II', 1280, 2440) + atlas.tobytes()

    elf = (ROOT / 'cache/anthology/system/SLUS_213.17').read_bytes()
    assets['system.elf'] = elf
    assets['resident.module'] = load_module(203)[1]
    assets['gold.module'] = load_module(526)[1]
    sound_source = records[205]
    with (ROOT / 'cache/anthology/X_DATA.BIN').open('rb') as stream:
        stream.seek(sound_source['offset'])
        bank = stream.read(sound_source['size'])
    assert sha(bank) == sound_source['sha256']
    assert bank[:8] == b'MOMO\x04\0\0\0'
    header_at, header_size = struct.unpack_from('<II', bank, 8)
    data_at, data_size = struct.unpack_from('<II', bank, 16)
    sound_header = bank[header_at:header_at + header_size]
    assert sound_header[0x50:0x58] == b'IECSigaV'
    samples = []
    for index in range(5):
        record_at = 0x50 + struct.unpack_from('<I', sound_header, 0x60 + index * 4)[0]
        offset, rate = struct.unpack_from('<IH', sound_header, record_at)
        assert rate == 22050
        samples.append((offset, rate))
    clips = []
    for index in [2, 3, 4]:
        offset, rate = samples[index]
        end = samples[index + 1][0] if index + 1 < len(samples) else data_size
        adpcm = bank[data_at + offset:data_at + end]
        clip = decode_menu_adpcm(adpcm)
        assert len(clip) == len(adpcm) // 16 * 28 * 2
        clips.append(clip)
    sound = bytearray(b'AANMSFX1' + struct.pack('<II', 22050, 3))
    cursor = 16 + 3 * 16
    for index, clip in enumerate(clips):
        sound.extend(struct.pack('<IIII', index + 2, cursor, len(clip) // 2, 1))
        cursor += len(clip)
    assets['menu-sfx.pcm'] = bytes(sound) + b''.join(clips)
    expected = {
        'icons.rgba': '162ed889730411376f3bf9965b2982e4d9e0d6324e05125fe55bda8c4539d297',
        'background.rgba': 'bcb2f6f8da016db0211ea6078cfbd5cbbeb22d9b9b1c3c98dc84ab650734dfdc',
        'font.rgba': 'a520f4ee3139a71bd80d05a7542347ec89bdcbd747f921585e8e72a66e105af5',
        'system.elf': '45023320e27d6b1bfa2c1f4ebbb66aa93e5b9117650fe78d87667dbcfbf469be',
        'resident.module': '3e050e285e0be320cd0c28a9ba997a7e9f643ab155744641ab21ae6297c6e016',
        'gold.module': '38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5',
        'menu-sfx.pcm': '8476f234e03a2ead7eee4836c141722cc0c758f38794d30e1b95e28d5bea6611',
    }
    assert {name: sha(data) for name, data in assets.items()} == expected
    manifest = []
    for name, data in assets.items():
        path = OUTPUT / name
        if not path.exists() or path.read_bytes() != data:
            path.write_bytes(data)
        manifest.append(dict(name=name, bytes=len(data), sha256=sha(data)))
    evidence = dict(
        original_ui_entry=193,
        encoded_ui_sha256=source['sha256'],
        decoded_ui_sha256=sha(ui),
        reference_state=str(reference.relative_to(ROOT)),
        reference_state_sha256=sha(reference.read_bytes()),
        original_memory_resource_address='1B9A000',
        complete_resource_matches_original_memory=True,
        font_bit_order='most-significant pair first',
        font_unpack_verification='evidence/native_options157/Original_Font_Recovery.json',
        original_sound_entry=205,
        original_sound_source_sha256=sound_source['sha256'],
        original_sound_sample_indices=[2,3,4],
        original_sound_sample_rate=22050,
        original_sound_decoder='offline native Python; complete output matches retained FFmpeg 7.1.6 reference SHA-256',
        original_sound_reference_pcm_frames=[len(clip) // 2 for clip in clips],
        assets=manifest,
    )
    (OUTPUT / 'manifest.json').write_text(json.dumps(evidence, indent=2) + '\n')
    lines = ['#pragma once', '#include <array>', '#include <cstdint>',
             'namespace alpha::native_options {',
             'struct AssetIdentity { const char* name; unsigned bytes; const char* sha256; };',
             'inline constexpr std::array originalMenuAssets{']
    lines += [f'    AssetIdentity{{"{r["name"]}", {r["bytes"]}, "{r["sha256"]}"}},' for r in manifest]
    lines += ['};', '}']
    header = ROOT / 'src/native_options/original_asset_identity.h'
    text = '\n'.join(lines) + '\n'
    if not header.exists() or header.read_text() != text:
        header.write_text(text)
    print(json.dumps(dict(passed=True, original_ui_byte_match=True, assets=len(manifest))))


if __name__ == '__main__':
    main()
