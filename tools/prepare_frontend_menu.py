#!/usr/bin/env python3
"""Prepare the approved background, supplied logos and selection light.

Original Anthology card textures and user-supplied artwork remain unchanged.
All logo RGB/alpha pixels come from the user's exact supplied PNG files.
Transparent outer padding may be cropped; no color key or resampling is used.
"""
from pathlib import Path
import hashlib
import json
import shutil
import struct
from PIL import Image
from recover_menu_assets import source_rgba

ROOT=Path(__file__).resolve().parents[1]
FOLDER=ROOT/'cache/menu'
MENU_MUSIC_NAME='menu-music.mp3'
MENU_MUSIC_SHA256='aaf69b38066d368fb2b236e45b81021745ce5f5ea2f4b8700fa182bc771bcda7'


def save(name,image,record):
    image=image.convert('RGBA');payload=b'AAMENU1\0'+struct.pack('<II',*image.size)+image.tobytes()
    (FOLDER/(name+'.rgba')).write_bytes(payload)
    record.update(name=name,dimensions=image.size,sha256=hashlib.sha256(payload).hexdigest())
    return record


def main():
    records=[]
    path=ROOT/'assets/source/alpha-anthology-logo.png'
    image=source_rgba(path);bounds=image.getbbox()
    records.append(save('anthology-logo',image.crop(bounds),{
        'source':str(path.relative_to(ROOT)),
        'source_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),
        'source_alpha_bounds':bounds,'method':'exact supplied RGBA; transparent outer padding cropped only'}))
    path=ROOT/'reference/frontend/cap_logo.png'
    image=source_rgba(path);bounds=image.getbbox()
    records.append(save('capcom-logo',image.crop(bounds),{
        'source':str(path.relative_to(ROOT)),
        'source_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),
        'source_alpha_bounds':bounds,'method':'exact supplied RGBA; transparent outer padding cropped only'}))
    for source in json.loads((ROOT/'reference/frontend/logos/manifest.json').read_text()):
        path=ROOT/source['file'];raw=path.read_bytes()
        if hashlib.sha256(raw).hexdigest()!=source['source_sha256']:raise ValueError('Logo source fingerprint differs')
        image=source_rgba(path)
        bounds=image.getbbox()
        image=image.crop(bounds);records.append(save(source['name']+'-logo',image,{**source,'source_alpha_bounds':bounds,'method':'unchanged source RGBA; transparent outer padding cropped only'}))
    path=ROOT/'reference/frontend/menu-background.png'
    records.append(save('menu-background',source_rgba(path),{'source':'reference/frontend/menu-background.png','source_sha256':hashlib.sha256(path.read_bytes()).hexdigest()}))
    path=ROOT/'assets/source/sfz3-sat-disc.png'
    records.append(save('saturn-zero3-disc',source_rgba(path),{'source':'assets/source/sfz3-sat-disc.png','source_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'method':'unchanged owner supplied disc image; aspect ratio preserved by UI'}))
    for name,filename in [('saturn-zero3-cover','sfz3-sat-cover.jpg'),('upper-dreamcast-disc','sfz3-match-disc.png')]:
        path=ROOT/'assets/source'/filename
        records.append(save(name,source_rgba(path),{'source':str(path.relative_to(ROOT)),'source_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'method':'unchanged supplied artwork; one uniform display scale'}))
    description=ROOT/'reference/frontend/saturn_description.txt'
    path=ROOT/'assets/source/publicity-cartridge.png'
    records.append(save('publicity-cartridge',source_rgba(path),{'source':str(path.relative_to(ROOT)),'source_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'method':'complete supplied cartridge image; uniform display scale'}))
    shutil.copyfile(description,FOLDER/'saturn-description.txt')
    records.append({'name':'saturn-description','source':str(description.relative_to(ROOT)),'sha256':hashlib.sha256(description.read_bytes()).hexdigest(),'method':'verbatim supplied description'})
    spot=Image.new('RGBA',(512,256));data=[]
    for y in range(256):
        for x in range(512):
            radius=((x-255.5)/255.5)**2+((y-127.5)/127.5)**2
            data.append((255,255,255,round(110*max(0,1-radius)**2)))
    spot.putdata(data);records.append(save('menu-spotlight',spot,{'source':'analytic elliptical alpha falloff'}))
    music=ROOT/'assets/source'/MENU_MUSIC_NAME
    if hashlib.file_digest(music.open('rb'),'sha256').hexdigest()!=MENU_MUSIC_SHA256:
        raise ValueError('The approved carousel music file changed')
    shutil.copyfile(music,FOLDER/MENU_MUSIC_NAME)
    records.append({'name':MENU_MUSIC_NAME,'source':str(music.relative_to(ROOT)),
                    'sha256':MENU_MUSIC_SHA256,'method':'original supplied MP3'})
    (ROOT/'evidence/frontend_menu_assets.json').write_text(json.dumps({'files':records},indent=2)+'\n')
    runtime=ROOT/'build/runtime/menu';runtime.mkdir(parents=True,exist_ok=True)
    (runtime/'max-picture.rgba').unlink(missing_ok=True)  # obsolete pre-MAX poster texture
    for path in FOLDER.iterdir():
        if path.is_file():shutil.copyfile(path,runtime/path.name)
    print(json.dumps({'prepared':len(records),'runtime':str(runtime)}))


if __name__=='__main__':main()
