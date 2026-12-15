"""Recover the original20px PS2 option font; no replacement desktop font."""
import hashlib,json,struct,sys
from pathlib import Path
from PIL import Image,ImageDraw
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from verify_training_dispatch import TrainingKernel,BASE,sx,MASK

class FontOracle(TrainingKernel):
    # Diagnostic-only SRA for the bounded original pixel-unpack fragment.
    # The player receives predecoded font pixels, never this instruction runner.
    def execute(self,pc):
        w=struct.unpack_from('<I',self.module,pc-BASE)[0]
        if w>>26==0 and w&63==3:
            t=w>>16&31;d=w>>11&31;shift=w>>6&31
            if d:self.r[d]=(sx(self.r[t],32)>>shift)&MASK
            self.r[0]=0;return None
        return super().execute(pc)

def glyph_index(code):
    # Original SLUS150A60..150AF4 then150B40..150B70. Full-width
    # English is stored in the original menus as two-byte Shift-JIS.
    lead,trail=code>>8,code&255
    row=2*(lead-(0x71 if lead<0xa0 else 0xb1))+1
    if trail>=0x80:trail-=1
    if trail>=0x9e:row+=1;column=trail-0x7d
    else:column=trail-0x1f
    return (row-0x21)*94+column-0x21

def main():
    elf=ROOT/'cache/anthology/system/SLUS_213.17';font=ROOT/'cache/anthology/system/SYSDATA.dec'
    core=elf.read_bytes();data=font.read_bytes();descriptor=struct.unpack_from('<14I',core,512+0x1834e0+4*56-0x100000)
    assert descriptor==(1,20,20,1,0,256,0x1834a0,2,0x1e80,100,0xbea00,0,0,0)
    assert len(data)==descriptor[10]==descriptor[8]*descriptor[9]
    fragment=core[512+0x150588-0x100000:512+0x1505b4-0x100000]
    for byte in range(256):
        k=FontOracle(fragment);k.r[11]=byte;k.r[16]=0x1000000
        k.run(BASE,BASE+len(fragment),stop_at_end=True)
        native=k.load(0x1000000,2)
        assert [native>>(4*p)&15 for p in range(4)]==[byte>>(6-2*p)&3 for p in range(4)]
    # Retain the rejected low-bit-first diagnostic as a negative control.
    # Neither glyph strip is a restored menu.
    letters='ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789';out=ROOT/'evidence/native_options157';out.mkdir(exist_ok=True)
    for order in ['least','most']:
        sheet=Image.new('RGB',(36*20,40),(0,0,0))
        for i,char in enumerate(letters):
            full=chr(ord(char)+0xfee0);sjis=full.encode('shift_jis');code=int.from_bytes(sjis,'big');glyph=glyph_index(code)
            euc=full.encode('euc_jp');assert glyph==(euc[0]-0xa1)*94+(euc[1]-0xa1)
            b=data[glyph*100:(glyph+1)*100];assert len(b)==100
            im=Image.new('RGB',(20,20))
            for y in range(20):
                for x in range(20):
                    shift=2*(x%4 if order=='least'else 3-x%4);value=(b[y*5+x//4]>>shift)&3
                    im.putpixel((x,y),(value*85,)*3)
            sheet.paste(im,(20*i,12))
        sheet.save(out/f'Font_Bit_Order_{order}_UNVERIFIED.png')
    record=dict(original_font_found=True,menu_restored=False,bit_order_verified=True,bit_order='most-significant pair first',original_unpack_byte_vectors=256,
                original_unpack_source=['150588','1505B4'],original_unpack_sha256=hashlib.sha256(fragment).hexdigest(),source_font=str(font.relative_to(ROOT)),
                source_font_sha256=hashlib.sha256(data).hexdigest(),source_elf_sha256=hashlib.sha256(core).hexdigest(),
                original_descriptor_runtime='1835C0',descriptor=list(descriptor),glyphs=descriptor[8],glyph_size=[20,20],bytes_per_glyph=100,
                sjis_to_index_source=['150A60','150AF4','150B40','150B70'],font_init='14FEF0',original_palette_runtime='1834A0',native_alpha_values=[0,42,85,128],native_alpha_full_scale=128,
                original_packed_font_preserved=True,replacement_font=False)
    (out/'Original_Font_Recovery.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))

if __name__=='__main__':main()
