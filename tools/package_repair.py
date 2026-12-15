"""Build the Anthology repair and full release with local HYPER MAX resources."""
import argparse
import hashlib
import json
from contextlib import ExitStack
from pathlib import Path
import shutil
import struct
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile

BUILD = "Hyper-MAX-Repair-2"
REPAIR = "Alpha_Anthology_HYPER_MAX_Repair_2_Windows_x64.zip"
GAME_DATA = "Alpha_Anthology_Windows_x64_HYPER_MAX_Data.zip"
TITLE_FILES = "data/hyper-max/"


def file_record(path):
    with path.open("rb") as source:
        digest = hashlib.file_digest(source, "sha256").hexdigest()
    return {"bytes": path.stat().st_size, "sha256": digest}


def add_files(archive, files):
    for name, path in sorted(files.items()):
        archive.write(path, name, compress_type=ZIP_STORED if path.suffix==".aop" else ZIP_DEFLATED)


def check_executable(exe):
    with exe.open("rb") as file:
        if file.read(2) != b"MZ":
            raise ValueError("Missing Windows executable header")
        file.seek(0x3C)
        offset, = struct.unpack("<I",file.read(4))
        file.seek(offset)
        if file.read(6) != b"PE\0\0\x64\x86":
            raise ValueError("Expected a Windows x64 executable")
    if BUILD.encode() not in exe.read_bytes():
        raise ValueError("Wrong Windows repair build")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("exe", "title", "part1", "part2", "part3", "output", "evidence"):
        parser.add_argument("--"+name,required=True,type=Path)
    args = parser.parse_args()
    check_executable(args.exe)
    evidence = json.loads(args.evidence.read_text())
    required = {"options_saved", "options_cold_reload", "gray_cells", "mode_arrows", "no_cross_side_banner", "standalone_com_both_sides"}
    if any(not evidence.get(key) for key in required):
        raise ValueError("HYPER MAX regression verification is incomplete")
    replacements = {"AlphaAnthology.exe":args.exe}
    supplement = {}
    audio = sorted((args.title/"audio").rglob("*"),
                   key=lambda p:(p.suffix==".aop",p.name))
    audio = [p for p in audio if p.is_file()]
    options = sorted(p for p in (args.title/"native-options").iterdir() if p.is_file())
    if sum(p.suffix==".aop" for p in audio)!=559 or len(options)!=8:
        raise ValueError("HYPER MAX audio or Options data is incomplete")
    for path in options:
        replacements[TITLE_FILES+path.relative_to(args.title).as_posix()] = path
    first_size = 0
    for path in audio:
        name = TITLE_FILES+path.relative_to(args.title).as_posix()
        if first_size + path.stat().st_size <= 109 * 1024**2:
            replacements[name] = path
            first_size += path.stat().st_size
        else:
            supplement[name] = path
    if TITLE_FILES+"audio/Y_0586.aop" not in supplement:
        raise ValueError("The launcher must require data from the second repair archive")

    inputs = [args.part1,args.part2,args.part3]
    output = args.output.resolve()
    output.mkdir(parents=True,exist_ok=True)
    first = output/args.part1.name
    extra = output/GAME_DATA
    repair = output/REPAIR
    with ZipFile(args.part1) as base:
        manifest = json.loads(base.read("BUILD_MANIFEST.json"))
    updates = {"archives":[path.name for path in inputs]+[extra.name], "build_id":BUILD,
               "hyper_max_uses_own_audio_and_options":True,
               "hyper_max_repair_2_verification":evidence}
    manifest.update(updates)
    rows = {entry["path"]:entry for entry in manifest["files"]}
    for files, volume in ((replacements,first),(supplement,extra)):
        for name, source in files.items():
            rows[name] = {"path":name,"archive":volume.name,**file_record(source)}
    manifest["files"] = list(rows.values())

    instructions = ("HYPER MAX Repair 2 for Windows x64\n\n"
        "Close Alpha Anthology. Extract this archive AND the HYPER MAX Data archive\n"
        "into the existing full Anthology folder, and allow files to be replaced.\n"
        "Both archives are required. Run Start_Alpha_Anthology.cmd or AlphaAnthology.exe.\n"
        "HYPER MAX reads its own audio and Options data from data/hyper-max.\n")
    full_readme = ("# Alpha Anthology full Windows x64 build\n\n"
        "Extract the three numbered ZIPs and the HYPER MAX Data ZIP into one folder. "
        "Run Start_Alpha_Anthology.cmd or AlphaAnthology.exe. Parts 2 and 3 from Repair 1 can be reused.\n\n"
        "HYPER MAX Fan Edition has its own audio, Options resources, and save directory. "
        "The disc-based Saturn, Dreamcast, and NAOMI players use their corresponding original media.\n")
    with ZipFile(repair,"w",ZIP_DEFLATED,compresslevel=6) as z:
        add_files(z,replacements)
        z.writestr("HYPER_MAX_REPAIR_2.txt",instructions.replace("\n","\r\n"))
    with ZipFile(extra,"w",ZIP_DEFLATED,compresslevel=6) as z:
        add_files(z,supplement)
    shutil.copyfile(args.part1,first)
    with TemporaryDirectory(dir=output) as work:
        stage = Path(work)
        for name, source in replacements.items():
            local=stage/name
            local.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(source,local)
        (stage/"README.md").write_text(full_readme)
        (stage/"BUILD_MANIFEST.json").write_text(json.dumps(manifest,indent=2)+"\n")
        subprocess.run(["zip","-q",str(first),*sorted(replacements),"README.md","BUILD_MANIFEST.json"],
                       cwd=stage,check=True)

    with ExitStack() as stack:
        packages = [first,args.part2,args.part3,extra]
        volumes = {p.name:stack.enter_context(ZipFile(p)) for p in packages}
        overlay = stack.enter_context(ZipFile(repair))
        if overlay.testzip() is not None:
            raise ValueError("Repair archive integrity check failed")
        for name, row in rows.items():
            volume=volumes[row["archive"]]
            with volume.open(name) as source:
                if volume.getinfo(name).file_size!=row["bytes"] or hashlib.file_digest(source,"sha256").hexdigest()!=row["sha256"]:
                    raise ValueError("Full package file differs: "+name)
            if name in replacements:
                with overlay.open(name) as source:
                    if hashlib.file_digest(source,"sha256").hexdigest()!=row["sha256"]:
                        raise ValueError("Repair overlay file differs: "+name)
    print(json.dumps({"verified_full_members":len(rows),"archives":
                      {p.name:file_record(p) for p in (first,extra,repair)}},indent=2))


if __name__=="__main__":
    main()
