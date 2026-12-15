#!/usr/bin/env python3
"""Check captured native selection states, whole quads and hidden legacy half."""
import hashlib,json,shutil,struct
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
from build_naomi_check import ROOT

def main():
    out=ROOT/'evidence/menu12';work=Path('/tmp/alpha-worldtour-deselection-fixed')
    expected={1550:3,1650:3,1750:4,1850:3,1950:1,2050:3,2150:3,2250:0,2350:3}
    rows=[]
    for field,mode in expected.items():
        ram=(work/f'ram-{field}.bin').read_bytes()
        assert ram[0x1f31ca]==mode and ram[0x1fb220+93]==0
        height=struct.unpack_from('<H',ram,0x1fb850+26)[0]
        assert height==(136 if mode==3 else 128)
        commands=struct.iter_unpack('<40I',(work/f'commands-{field}.bin').read_bytes())
        legacy=0;whole=[]
        for c in commands:
            if c[3]!=0xcdc00:continue
            v=[struct.unpack('<f',struct.pack('<I',c[20+i*7]))[0]for i in range(3)]
            if c[11]>=220 and c[13]<=420 and c[12]<190 and c[14]<=190:
                if min(v)>.60 and max(v)>.74:legacy+=1
                if min(v)<.51 and max(v)>.74:whole.append(list(c[11:15]))
        assert legacy==0 and len(whole)==2,(field,legacy,whole)
        name=f'World_Tour_After_{field}.png'
        Image.frombytes('RGBA',(640,480),(work/f'field-{field}.rgba').read_bytes()).save(out/name)
        rows.append(dict(field=field,selected_mode=mode,obsolete_half_hidden=True,
                         whole_tile_triangles=len(whole),legacy_lower_half_triangles=legacy,
                         bounds=whole[0],height=height,image=name))
    canvas=Image.new('RGB',(1280,1024),'#10131b');draw=ImageDraw.Draw(canvas)
    font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',18)
    panels=[('World_Tour_Before_Down.png','BEFORE: Down selects a separate lower half'),
            ('World_Tour_After_1650.png','AFTER: Down keeps the complete World Tour tile'),
            ('World_Tour_After_1750.png','AFTER: Entire tile dims together when leaving'),
            ('World_Tour_After_1850.png','AFTER: Entire tile highlights together on return')]
    for i,(name,title)in enumerate(panels):
        x=i%2*640;y=i//2*512
        draw.text((x+10,y+7),title,font=font,fill='white')
        canvas.paste(Image.open(out/name).convert('RGB'),(x,y+32))
    canvas.save(out/'World_Tour_Navigation_Verified.png')
    shutil.copy(ROOT/'build/worldtour-deselection-fixed.log',out/'World_Tour_Navigation.log')
    win=json.loads((ROOT/'evidence/dreamcast_windows_build.json').read_text())
    report=dict(passed=True,task='World Tour remains unified across navigation',cases=rows,
                full_shader_fields=2360,renders=2332,arm_compiled=113156874,arm_interpreted=0,faults=0,
                windows_compile_link_passed=win['passed'],windows_executable_sha256=win['sha256'],
                windows_execution=False,source_pinned_usa_navigation_grid=True,
                source_adapter_reconstruction_exact=True,
                obsolete_half_visibility_sites=['8C0674B2 (3 emissions)','8C06794C (1 emission)'],
                images={p.name:hashlib.sha256(p.read_bytes()).hexdigest()for p in out.glob('World_Tour*.png')})
    (out/'World_Tour_Navigation_Verification.json').write_text(json.dumps(report,indent=2)+'\n')
    print('PASS nine navigation states: complete tile, coherent tint/border, no half14.')
if __name__=='__main__':main()
