#!/usr/bin/env python3
"""Bind HYPER MAX and optional Upper inventories to original selector code."""
from pathlib import Path
import argparse,hashlib,json
from hyper_max_stage_entries import PROGRAM_SHA256
ROOT=Path(__file__).resolve().parents[1]
def check(program,key,expected,max_at,masks_at):
 data=program.read_bytes();digest=hashlib.sha256(data).hexdigest()
 if digest!=expected:raise ValueError('Wrong '+key+' program revision')
 if data[max_at:max_at+6]!=bytes.fromhex('0c6d004ec314'):raise ValueError('Native cursor maximum changed')
 if data[masks_at:masks_at+18]!=bytes.fromhex('223cc01c00000c0000206d06223cffffff00'):raise ValueError('Native selector masks changed')
 maximum=int.from_bytes(data[max_at+2:max_at+4],'big')//2;low=int.from_bytes(data[masks_at+2:masks_at+6],'big');high=int.from_bytes(data[masks_at+14:masks_at+18],'big')
 valid=[str(n) for n in range(maximum+1) if not ((low if n<32 else high)>>(n&31))&1]
 actual=json.loads((ROOT/'reference/retail_stage_inventories.json').read_text())[key]
 if actual!=valid:raise ValueError(f'{key} inventory differs: {actual}, expected {valid}')
 return {'edition':key,'passed':True,'program_sha256':digest,'native_cursor_maximum':maximum,'native_exclusion_masks':[hex(low),hex(high)],'valid_stages':valid,'count':len(valid),'source_offsets':[f'{max_at:06X}',f'{masks_at:06X}']}
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--program',required=True,type=Path);p.add_argument('--upper-program',type=Path);a=p.parse_args()
 rows=[check(a.program,'hyper-max',PROGRAM_SHA256,0x81dee,0x81e0c)]
 if a.upper_program:rows.append(check(a.upper_program,'upper-ps2','87a1a6cc6350ffe19d177678fd7fa533b2f62287f507e4e2f34b93ee218680ee',0x57782,0x577a0))
 print(json.dumps({'passed':True,'editions':rows},indent=2))
if __name__=='__main__':main()
