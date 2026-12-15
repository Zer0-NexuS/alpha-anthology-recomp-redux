"""Package and check a clean Windows HYPER MAX installation."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile

from stage_windows_opus import audit_codec_directory

BUILD = "Hyper-MAX-Repair-3"
ZIP_NAME = "HYPER_Street_Fighter_Alpha_MAX_Windows_x64.zip"
PLAYER_ZIP = "HYPER_MAX_Repair_3_Game_and_Player_Windows_x64.zip"


def file_hash(path):
    with path.open("rb") as source:
        return hashlib.file_digest(source,"sha256").hexdigest()


def check_player(path):
    with path.open("rb") as file:
        if file.read(2)!=b"MZ":
            raise ValueError("Missing Windows executable header")
        file.seek(0x3C)
        offset,=struct.unpack("<I",file.read(4))
        file.seek(offset)
        if file.read(6)!=b"PE\0\0\x64\x86":
            raise ValueError("Expected a Windows x64 executable")
    if BUILD.encode() not in path.read_bytes():
        raise ValueError("Wrong Windows player build")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("exe","published","out","stage"):
        parser.add_argument("--"+name,type=Path,required=True)
    parser.add_argument("--companion",type=Path)
    args=parser.parse_args()
    check_player(args.exe)
    stage=args.stage
    root=stage/"data/hyper-max"
    args.out.mkdir(parents=True,exist_ok=True)
    if not root.is_dir() or (stage/"data/alpha3").exists() or (stage/"data/hyper").exists():
        raise ValueError("Expected a clean HYPER MAX-only stage")
    required=("program.bin","program_extra.bin","graphics.bin","tables/carte.txt",
              "voices.bin","max-title-badge.rgba","audio/commands.bin","audio/shouts.bin",
              "audio/Y_0586.aop","audio/codecs/libopus-0.dll","native-options/hyper.module")
    for name in required:
        if not (root/name).is_file():
            raise ValueError("Incomplete HYPER MAX payload: "+name)
    if len(list((root/"audio").glob("*.aop")))!=559 or len(list((root/"native-options").iterdir()))!=8:
        raise ValueError("Incomplete MAX soundtrack or native Options")
    audit_codec_directory(root/"audio/codecs")
    with ZipFile(args.published) as full:
        full.extract("SDL3.dll",stage)
        expected_base = {row["path"]:row for row in json.loads(full.read("BUILD_MANIFEST.json"))["files"]}
    runtime={}
    for path in (stage/"data").rglob("*"):
        if path.is_file():
            name=path.relative_to(stage).as_posix()
            row=expected_base[name]
            if path.stat().st_size!=row["bytes"] or file_hash(path)!=row["sha256"]:
                raise ValueError("Published file differs: "+name)
            runtime[name]=path
    runtime.update({"AlphaAnthology.exe":args.exe,"SDL3.dll":stage/"SDL3.dll"})
    records={name:{"sha256":file_hash(path),"bytes":path.stat().st_size}
             for name,path in sorted(runtime.items())}
    play=("@echo off\r\n"
          'start "" "%~dp0AlphaAnthology.exe" --launch-game hyper-max\r\n')
    addon_files=set()
    if args.companion:
        with ZipFile(args.companion) as companion:
            for name in companion.namelist():
                row=records[name]
                with companion.open(name) as file:
                    if companion.getinfo(name).file_size!=row["bytes"] or hashlib.file_digest(file,"sha256").hexdigest()!=row["sha256"]:
                        raise ValueError("Companion game file differs: "+name)
                addon_files.add(name)
        if "data/hyper-max/audio/Y_0586.aop" not in addon_files:
            raise ValueError("Companion soundtrack data is incomplete")
    install = (f"Extract this ZIP and {args.companion.name}\r\n"
               "into the SAME folder. Then open Play_HYPER_MAX.cmd.\r\n" if args.companion else
               "Extract this entire ZIP into one folder. Open Play_HYPER_MAX.cmd.\r\n")
    readme=("HYPER Street Fighter Alpha MAX — Windows x64\r\n\r\n"
            +install+
            "To update a full Anthology installation, extract into the folder\r\n"
            "that already contains AlphaAnthology.exe and allow replacement.\r\n"
            "The Anthology carousel can then launch HYPER MAX as well.\r\n")
    destination=args.out/(PLAYER_ZIP if args.companion else ZIP_NAME)
    volumes={name:args.companion.name if name in addon_files else destination.name for name in records}
    with ZipFile(destination,"w",ZIP_DEFLATED,compresslevel=6) as archive:
        for name,path in sorted(runtime.items()):
            if name not in addon_files:
                archive.write(path,name,compress_type=ZIP_STORED if path.suffix==".aop" else ZIP_DEFLATED)
        archive.writestr("Play_HYPER_MAX.cmd",play)
        archive.writestr("README_HYPER_MAX.txt",readme.encode("utf-8"))
        archive.writestr("HYPER_MAX_MANIFEST.json",json.dumps(
            {"build_id":BUILD,"files":{name:{**row,"archive":volumes[name]} for name,row in records.items()}},indent=2)+"\n")
    with ZipFile(destination) as archive:
        if len(set(archive.namelist()))!=len(records)-len(addon_files)+3:
            raise ValueError("Unexpected package entries")
        for name,row in records.items():
            if name in addon_files:
                continue
            with archive.open(name) as file:
                if archive.getinfo(name).file_size!=row["bytes"] or hashlib.file_digest(file,"sha256").hexdigest()!=row["sha256"]:
                    raise ValueError("Packaged game file differs: "+name)
    print(json.dumps({"build":BUILD,"files_verified":len(records),"archive":destination.name,
                      "bytes":destination.stat().st_size,"sha256":file_hash(destination)},indent=2))


if __name__=="__main__":
    main()
