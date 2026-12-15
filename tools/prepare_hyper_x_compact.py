#!/usr/bin/env python3
"""Losslessly compress original HYPER X audio without changing any samples."""
import argparse
import ctypes
import hashlib
import json
from pathlib import Path
import struct
import zlib

ROOT=Path(__file__).resolve().parents[1]

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--output',type=Path,required=True)
    args=ap.parse_args();args.output.mkdir(parents=True,exist_ok=True)
    records={r['index']:r for r in json.loads((ROOT/'evidence/anthology_afs_manifest.json').read_text())}
    lib=ctypes.CDLL('libzstd.so.1')
    lib.ZSTD_compressBound.argtypes=[ctypes.c_size_t];lib.ZSTD_compressBound.restype=ctypes.c_size_t
    lib.ZSTD_compress.argtypes=[ctypes.c_void_p,ctypes.c_size_t,ctypes.c_void_p,ctypes.c_size_t,ctypes.c_int];lib.ZSTD_compress.restype=ctypes.c_size_t
    lib.ZSTD_decompress.argtypes=[ctypes.c_void_p,ctypes.c_size_t,ctypes.c_void_p,ctypes.c_size_t];lib.ZSTD_decompress.restype=ctypes.c_size_t
    lib.ZSTD_isError.argtypes=[ctypes.c_size_t];lib.ZSTD_isError.restype=ctypes.c_uint
    results=[]
    for index in range(313,347):
        original=ROOT/f'build/runtime/hyper/audio/X_{index:04d}.raw';data=original.read_bytes()
        if len(data)!=records[index]['size'] or hashlib.sha256(data).hexdigest()!=records[index]['sha256']:
            raise ValueError('Original X bank identity differs: '+str(index))
        target=ctypes.create_string_buffer(lib.ZSTD_compressBound(len(data)))
        size=lib.ZSTD_compress(target,len(target),data,len(data),19)
        if lib.ZSTD_isError(size):raise ValueError('X bank compression failed')
        packed=target.raw[:size];restored=ctypes.create_string_buffer(len(data))
        got=lib.ZSTD_decompress(restored,len(restored),packed,len(packed))
        if got!=len(data) or restored.raw!=data:raise ValueError('Lossless X bank verification failed')
        wrapped=b'AXZSTD1\0'+struct.pack('<II',len(data),zlib.crc32(data))+packed
        path=args.output/f'X_{index:04d}.xsz';path.write_bytes(wrapped)
        results.append(dict(index=index,file=path.name,bytes=len(wrapped),sha256=hashlib.sha256(wrapped).hexdigest(),
            original_file=original.name,original_bytes=len(data),original_sha256=records[index]['sha256']))
    result={'format':'Zstandard level 19; exact original X audio after decompression',
        'lossless':True,'no_channel_reduction':True,'original_bytes':sum(r['original_bytes'] for r in results),
        'compact_bytes':sum(r['bytes'] for r in results),'files':results}
    (args.output/'compact_x.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k!='files'},indent=2))

if __name__=='__main__':main()
