#!/usr/bin/env python3
"""Fail closed on stale filter/layer source, manifests or embedded GPU bytes."""
import argparse,hashlib,json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(b):return hashlib.sha256(b).hexdigest()
def array(path,name):
 text=path.read_text();match=re.search(r'unsigned char\s+'+re.escape(name)+r'\[\]\s*=\s*\{([^}]+)\}',text)
 assert match,f'Missing embedded shader: {path}/{name}'
 b=bytes(int(v.strip(),0)for v in match[1].split(',')if v.strip());assert b[:4]==b'\x03\x02\x23\x07';return b
def main():
 p=argparse.ArgumentParser();p.add_argument('--binary',type=Path);a=p.parse_args();rows=[]
 meta=json.loads((ROOT/'reference/publicity_presentation_shaders.json').read_text())
 for row in meta['shaders']:
  source=ROOT/row['source'];assert sha(source.read_bytes())==row['source_sha256'],'Filter source changed without recompilation'
  b=array(ROOT/'src/publicity/shaders/precompiled.h',source.suffix[1:]);assert sha(b)==row['spirv_sha256']and len(b)==row['bytes'];rows.append((source.name,b))
 meta=json.loads((ROOT/'reference/publicity_layer_shader.json').read_text())
 for key in ['source','common_source']:assert sha((ROOT/meta[key]).read_bytes())==meta[key+'_sha256'if key=='source'else'common_sha256'],'Layer source changed without recompilation'
 header=ROOT/'src/publicity/shaders/layers_precompiled.h';b=array(header,'layers')
 assert sha(b)==meta['spirv_sha256']and len(b)==meta['bytes']and sha(header.read_bytes())==meta['embedded_header_sha256'];rows.append(('layers.frag',b))
 if a.binary:
  binary=a.binary.read_bytes()
  for name,b in rows:assert b in binary,f'Executable does not embed the checked {name} program'
 print(json.dumps(dict(passed=True,source_manifest_and_actual_embedded_arrays_exact=True,shader_count=len(rows),executable_program_bytes_checked=bool(a.binary))))
if __name__=='__main__':main()
