#!/usr/bin/env python3
"""Package translated Hyper banks and Anthology X members for FBNeo."""
from pathlib import Path
import json
import zipfile

ROOT = Path(__file__).resolve().parent
BANKS = ROOT / "build/hyper_banks"
X = ROOT.parent / "anthology/all_x"
OUT = ROOT / "deliverables"
OUT.mkdir(exist_ok=True)
LAYOUT = json.loads((BANKS / "layout.json").read_text())

files = [BANKS / n for n in ("initial.bin", "root.bin", "services.bin", "dispatch.bin", "bank_files.txt")]
files += [BANKS / bank["file"] for bank in LAYOUT["banks"]]
files += sorted(p for p in X.glob("X_*.*") if p.suffix in (".raw", ".dec"))
audio = sorted((ROOT / "build/hyper_audio").glob("Y_*.adx"))
assert len(audio) == 559
assert len({p.name for p in files}) == len(files)
assert all(p.is_file() and p.stat().st_size for p in files)

groups = [("hsfan", files)]
chunk, size = [], 0
for path in audio:
    if chunk and size + path.stat().st_size > 360 * 1024 * 1024:
        groups.append((f"hsfana{len(groups):02}", chunk))
        chunk, size = [], 0
    chunk.append(path)
    size += path.stat().st_size
if chunk:
    groups.append((f"hsfana{len(groups):02}", chunk))
assert len(groups) == 6
infos = []
for name, members in groups:
    rom = OUT / (name + ".zip")
    with zipfile.ZipFile(rom, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=1) as archive:
        for path in members:
            archive.write(path, path.name)
    with zipfile.ZipFile(rom) as archive:
        assert archive.testzip() is None
        infos.extend(archive.infolist())
    print(f"{rom.name}: {len(members)} files, {rom.stat().st_size} bytes", flush=True)

catalog = ROOT / "windows_hyper_port/rom_catalog.hpp"
def line(info, index=None):
    if index is None:
        return f'{{"{info.filename}",0x{info.file_size:x},0x{info.CRC:08x},BRF_PRG | BRF_ESS}},'
    return f'{{"{info.filename}",{index},{info.file_size},0x{info.CRC:08x}}},'

catalog.write_text(
    "// Generated from hsfan.zip by make_hyper_rom.py.\n"
    + 'static char native_zip_names[][16]={' + ','.join('"'+name+'"' for name,_ in groups) + '};\n'
    + "static INT32 NativeGetZipName(char** name,UINT32 i){if(!name)return 1;if(i>=sizeof(native_zip_names)/sizeof(native_zip_names[0])){*name=nullptr;return 1;}*name=native_zip_names[i];return 0;}\n"
    +
    "struct NativeRomFile{const char* name;unsigned index,size,crc;};\n"
    "static const NativeRomFile native_rom_files[]={\n"
    + "\n".join(line(info, index) for index, info in enumerate(infos))
    + "\n};\nstatic struct BurnRomInfo HsfanRomDesc[]={\n"
    + "\n".join(line(info) for info in infos)
    + "\n};\nSTD_ROM_PICK(Hsfan)\nSTD_ROM_FN(Hsfan)\n"
)
print(f"{len(groups)} archives, {len(infos)} total members")
