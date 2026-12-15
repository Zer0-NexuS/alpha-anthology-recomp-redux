#!/usr/bin/env python3
"""Convert original HYPER Y audio to stereo Opus with exact source timing.

The AOP container preserves the original ADX timing header and stores ordinary
Opus audio packets, encoder pre-skip and end trimming. No X audio is changed.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor, wait, FIRST_COMPLETED
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import zlib

from chd_iso import ChdIso

ROOT = Path(__file__).resolve().parents[1]
PROFILE = 'Opus stereo 128000 VBR audio complexity10 20ms; AOP v1'


def opus_packets(data):
    packets, current = [], bytearray()
    at, serial, sequence, final = 0, None, 0, None
    while at < len(data):
        if data[at:at+5] != b'OggS\x00' or at+27 > len(data):
            raise ValueError('Invalid encoder Ogg page')
        flags, count = data[at+5], data[at+26]
        granule, page_serial, page_sequence = struct.unpack_from('<QII', data, at+6)
        if serial is None:
            serial = page_serial
        if page_serial != serial or page_sequence != sequence or bool(flags&1) != bool(current):
            raise ValueError('Unexpected Opus page sequence/continuation')
        sequence += 1
        lace = data[at+27:at+27+count]
        if len(lace) != count:
            raise ValueError('Incomplete Opus lacing')
        body = at+27+count
        for n in lace:
            if body+n > len(data):
                raise ValueError('Incomplete Opus packet')
            current.extend(data[body:body+n])
            body += n
            if n < 255:
                packets.append(bytes(current))
                current.clear()
        at = body
        if flags&4:
            final = granule
            if at != len(data):
                raise ValueError('Unexpected chained Opus stream')
    if current or final is None or len(packets) < 3:
        raise ValueError('Incomplete Opus stream')
    head = packets[0]
    if len(head) != 19 or head[:8] != b'OpusHead' or head[9] != 2 or head[18] != 0:
        raise ValueError('Stereo Opus mapping required')
    if struct.unpack_from('<h', head, 16)[0] != 0 or not packets[1].startswith(b'OpusTags'):
        raise ValueError('Unexpected Opus gain/tags')
    skip = struct.unpack_from('<H', head, 10)[0]
    if final <= skip:
        raise ValueError('Empty Opus stream')
    return packets[2:], skip, final-skip


def convert(record, data, output):
    rate, frames = record['sample_rate'], record['samples']
    encoded = subprocess.run(['ffmpeg', '-hide_banner', '-loglevel', 'error',
        '-fflags', '+bitexact', '-f', 'adx', '-i', 'pipe:0', '-map_metadata', '-1',
        '-af', f'atrim=end_sample={frames}', '-ac', '2', '-ar', '48000',
        '-c:a', 'libopus', '-b:a', '128k', '-vbr', 'on', '-compression_level', '10',
        '-application', 'audio', '-frame_duration', '20', '-f', 'opus', 'pipe:1'],
        input=data, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True).stdout
    packets, skip, valid = opus_packets(encoded)
    if abs(valid-round(frames*48000/rate)) > 1:
        raise ValueError('Opus duration differs: '+record['file'])
    table = struct.pack('<'+'I'*len(packets), *map(len, packets))
    header = bytearray(128)
    header[:8] = b'AOPUS01\x00'
    struct.pack_into('<12I', header, 8, 1, 2, rate, frames, skip, valid,
                     len(packets), len(data), 128000, sum(map(len, packets)), 0, 0)
    header[56:120] = data[:64]
    struct.pack_into('<II', header, 120, zlib.crc32(header[:120]), zlib.crc32(table))
    compact = bytes(header)+table+b''.join(packets)
    path = output/Path(record['file']).with_suffix('.aop')
    partial = path.with_suffix('.partial.aop')
    partial.write_bytes(compact)
    partial.replace(path)
    return dict(index=record['index'], file=path.name, bytes=len(compact),
        sha256=hashlib.sha256(compact).hexdigest(), original_file=record['file'],
        original_bytes=len(data), original_sha256=record['sha256'],
        original_sample_rate=rate, original_samples=frames, output_channels=2,
        decoded_48k_frames=valid, pre_skip=skip, packets=len(packets))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--disc', type=Path, required=True)
    ap.add_argument('--output', type=Path, required=True)
    ap.add_argument('--index', type=int, action='append')
    args = ap.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    catalog = json.loads((ROOT/'build/runtime/hyper/audio/streams.json').read_text())
    chosen = [r for r in catalog if args.index is None or r['index'] in args.index]
    report = args.output/'compact_music.json'
    previous = json.loads(report.read_text()) if report.exists() else {'profile':PROFILE, 'files':[]}
    if previous['profile'] != PROFILE:
        raise ValueError('Different codec profile in output cache')
    finished = {r['index']:r for r in previous['files']}
    def save(result):
        finished[result['index']] = result
        records = sorted(finished.values(), key=lambda r:r['index'])
        manifest = {'profile':PROFILE, 'output_channels':2, 'complete':len(records)==len(catalog),
                    'original_bytes':sum(r['original_bytes'] for r in records),
                    'compact_bytes':sum(r['bytes'] for r in records), 'files':records}
        report.write_text(json.dumps(manifest, indent=2)+'\n')
        if len(records)%20 == 0 or len(records)==len(chosen):
            print(f'Stereo Opus: {len(records)}/{len(catalog)} verified source tracks converted', flush=True)
    disc = ChdIso(args.disc)
    try:
        y = next(r for r in disc.entries if r['path']=='/Y_DATA.BIN')
        pending = set()
        with ThreadPoolExecutor(max_workers=2) as pool:
            for record in chosen:
                old = finished.get(record['index'])
                if old and old['original_sha256']==record['sha256']:
                    path = args.output/old['file']
                    if path.exists() and hashlib.sha256(path.read_bytes()).hexdigest()==old['sha256']:
                        continue
                data = disc.read(y['lba']*2048+record['offset'], record['size'])
                if len(data)!=record['size'] or hashlib.sha256(data).hexdigest()!=record['sha256']:
                    raise ValueError('Original audio identity differs: '+record['file'])
                pending.add(pool.submit(convert, record, data, args.output))
                if len(pending) >= 2:
                    done, pending = wait(pending, return_when=FIRST_COMPLETED)
                    for future in done:
                        save(future.result())
            for future in pending:
                save(future.result())
    finally:
        disc.fp.close()
    print(json.dumps({'profile':PROFILE, 'converted':len(finished),
        'original_bytes':sum(r['original_bytes'] for r in finished.values()),
        'compact_bytes':sum(r['bytes'] for r in finished.values()), 'channels':2}, indent=2))


if __name__ == '__main__':
    main()
