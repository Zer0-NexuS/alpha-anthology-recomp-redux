"""Original e206 instruction vectors for Extra flags, versus and BGM bias.

Private bounded source execution only. The BGM calculation is not proof of
actual playback, track availability or the production native-core hook.
"""
import hashlib,itertools,json,struct,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
DRAFT=ROOT
sys.path.insert(0,str(ROOT/'tools'))
from verify_training_dispatch import TrainingKernel,BASE

def main():
    module=(ROOT/'cache/menu/native-options/alpha.module').read_bytes()
    sha=lambda b:hashlib.sha256(b).hexdigest()
    assert sha(module)=='6049bda3a1196e0cc09d4a35ed1cd74259685c96bc7d38f75c1d4b29bd2be84d'
    native,saved=0x1000000,0x2000000
    scalar=bytearray(b'ALNSCL01'+struct.pack('<I',7680));scalar_cases=0
    for values in itertools.product(range(8),range(4),range(5),range(4),range(3),range(2)):
        for bgm in range(2):
            k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(0x19e438,saved,4)
            for n,value in enumerate(values):k.store(saved+0x15c+n,value,1)
            k.store(saved+0x164,bgm,1);k.run(0x3d9004,0x3d90d0,stop_at_end=True)
            result=bytes(k.load(native+offset,1)for offset in [0x1a0,0x1a1,0x1a2,0x1a3,0x1a4,0x1bb,0x1ce,0x198])
            assert result==bytes(values[:4])+bytes([values[4]+1,values[5],bgm,1])
            scalar+=bytes(values)+bytes([bgm])+result;scalar_cases+=1
    scalar_path=ROOT/'cache/tests/alpha_scalar_vectors180.bin';scalar_path.write_bytes(scalar)
    vectors=bytearray();readers=[]
    for reader in range(21):
        at=0x3d9390+reader*0x30;words=struct.unpack_from('<10I',module,at-BASE)
        assert words==(0x3c027000,0x8c421114,0x8042c952+reader//7,0x0002163c,0x0002163f,
                       0x30420000|(1<<(reader%7)),0x3c037000,0xac621150,0x03e00008,0)
        displacement=-0x36ae+reader//7;mask=1<<(reader%7)
        for value in range(256):
            k=TrainingKernel(module);k.store(0x70001114,native,4);k.r[31]=0xbadf00
            k.store(native+displacement,value,1)
            assert k.run(at,at+0x28)==0xbadf00
            actual=k.load(0x70001150,4);assert actual==value&mask
            vectors.extend(struct.pack('<BBBB',reader,value,actual,mask))
        readers.append(dict(source=f'{at:X}',saved=f'{0x166+reader//7:X}',
                            native_byte=f'{((0xff8000+displacement)^1):X}',mask=mask))
    data=b'ALNFLG01'+struct.pack('<I',21*256)+vectors
    out=DRAFT/'cache/tests/alpha_extra_source_vectors180.bin';out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(data)
    versus=[]
    for p1 in range(2):
        for p2 in range(2):
            k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(0x19e438,saved,4)
            k.store(saved+0x162,p1,1);k.store(saved+0x163,p2,1)
            k.run(0x3df220,0x3df250,stop_at_end=True)
            assert k.load(native-0x3720,1)==p1 and k.load(native-0x371f,1)==p2
            versus.append([p1,p2])
    bgm=[]
    for version in range(2):
        for sound in range(512):
            k=TrainingKernel(module);k.store(0x70001114,native,4);k.store(native+0x1ce,version,1)
            k.store(0x70001124,sound,2);k.run(0x2035d4,0x203650,stop_at_end=True)
            bias=k.load(0x70001144,4);actual=k.load(0x70001124,2)
            assert bias==(0 if version else 32) and actual==sound+bias
            bgm.append([version,sound,bias,actual])
    proof=dict(module_sha256=sha(module),scalar_cases=scalar_cases,scalar_vector_sha256=sha(scalar),scalar_source=['3D9004','3D90D0'],scalar_maxima=[7,3,4,3,2,1],extra_readers=readers,extra_vector_cases=21*256,
               extra_vector_sha256=sha(data),opaque_high_bits_not_exposed=True,versus_source=['3DF220','3DF250'],
               versus_saved=['162','163'],versus_native=['FF48E1','FF48E0'],versus_cases=versus,
               bgm_source=['2035D4','203650'],bgm_saved='164',bgm_native='FF81CF',
               bgm_cases=len(bgm),cps2_sound_id_bias=32,cps1_sound_id_bias=0,
               bgm_vector_sha256=sha(json.dumps(bgm).encode()),
               bgm_source_words=[dict(address=f'{a:X}',word=f'{struct.unpack_from("<I",module,a-BASE)[0]:08X}')for a in range(0x2035d4,0x203650,4)],
               versus_source_words=[dict(address=f'{a:X}',word=f'{struct.unpack_from("<I",module,a-BASE)[0]:08X}')for a in range(0x3df220,0x3df250,4)],actual_music_playback=False,
               native_core_flag_comparison=False,title_entry=False,runtime_decoder=False,
               script_sha256=sha(Path(__file__).read_bytes()),
               kernel_sha256=sha((ROOT/'tools/verify_training_dispatch.py').read_bytes()))
    (DRAFT/'evidence/alpha180/Original_Alpha_Data_Oracle.json').write_text(json.dumps(proof,indent=2)+'\n')
    (DRAFT/'evidence/alpha180/Original_Alpha_BGM_Vectors.json').write_text(json.dumps(bgm)+'\n')
    print(json.dumps({k:v for k,v in proof.items()if k not in ('extra_readers','bgm_source_words','versus_source_words')},indent=2))

if __name__=='__main__':main()
