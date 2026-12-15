"""Package a verified Anthology collection executable as a repair and full Part 1."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile

BUILD = "Hyper-MAX-Repair-1"
LOGO_PATH = "data/menu/hyper-max-logo.rgba"
EXE_PATH = "AlphaAnthology.exe"


def replay_result(log):
    text = log.read_text()
    match = re.search(r'^Native fields executed (\d+), battle fields (\d+), results field (\d+)$', text, re.M)
    if not match or "Interpreted 0\n" not in text or "STRICT_NATIVE_MISSING" in text:
        raise ValueError(f"{log.name} did not pass strict native replay")
    fields, battle_fields, results = map(int, match.groups())
    return {"native_fields": fields, "battle_fields": battle_fields, "results_field": results}


def check_windows_exe(path):
    with path.open("rb") as file:
        if file.read(2) != b"MZ":
            raise ValueError("Missing Windows executable header")
        file.seek(0x3C)
        header, = struct.unpack("<I", file.read(4))
        file.seek(header)
        if file.read(6) != b"PE\0\0\x64\x86":
            raise ValueError("Expected a Windows x64 PE executable")
        file.seek(header + 24)
        if file.read(2) != b"\x0b\x02":
            raise ValueError("Expected a PE32+ optional header")
    if BUILD.encode() not in path.read_bytes():
        raise ValueError("Missing repair build ID")


def record(path):
    with path.open("rb") as file:
        checksum = sha256()
        for data in iter(lambda: file.read(1024 * 1024), b""):
            checksum.update(data)
    return {"bytes": path.stat().st_size, "sha256": checksum.hexdigest()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("exe", "logo", "old-part1", "output", "logs"):
        parser.add_argument("--" + name, required=True, type=Path)
    args = parser.parse_args()
    check_windows_exe(args.exe)
    with args.logo.open("rb") as file:
        magic, width, height = struct.unpack("<8sII",file.read(16))
        if magic != b"AAMENU1\0" or args.logo.stat().st_size != 16 + 4 * width * height:
            raise ValueError("Malformed HYPER MAX menu logo")

    logs = {k: replay_result(args.logs / f"release-{k}.log")
            for k in ("start", "training", "nav", "com-01", "com-10")}
    if any(logs[k]["results_field"] == 0 for k in ("com-01", "com-10")):
        raise ValueError("COM replays must reach the Versus results screen")
    if not re.search(r"^Field \d+ status 2 2 4 ", (args.logs / "release-start.log").read_text(), re.M):
        raise ValueError("Start replay must reach character select")
    files = {EXE_PATH: args.exe, LOGO_PATH: args.logo}
    report = {
        "build_id": BUILD,
        "platform": "Windows x64",
        "windows_desktop_execution_verified": False,
        "core_replays": logs,
        "files": {name: record(path) for name, path in files.items()},
    }

    args.output.mkdir(parents=True, exist_ok=True)
    output = args.output.resolve()
    hotfix = output / "Alpha_Anthology_HYPER_MAX_Repair_1_Windows_x64.zip"
    full = output / args.old_part1.name
    with ZipFile(hotfix, "w", ZIP_DEFLATED, compresslevel=6) as archive:
        for name, path in files.items():
            archive.write(path, name)
        archive.writestr("HYPER_MAX_REPAIR_1.txt", (
            "Alpha Anthology HYPER MAX Repair 1 for Windows x64\r\n\r\n"
            "Close Alpha Anthology and extract this ZIP into the existing Anthology folder\r\n"
            "that contains AlphaAnthology.exe. Allow both files to be replaced. Launch\r\n"
            "Start_Alpha_Anthology.cmd or AlphaAnthology.exe.\r\n\r\n"
            "This repair uses the data in the three full collection archives. For a fresh\r\n"
            "installation, use the updated Part 1 with the original Parts 2 and 3.\r\n"
        ))
        archive.writestr("HYPER_MAX_REPAIR_1.json", json.dumps(report, indent=2) + "\n")

    with ZipFile(args.old_part1) as old:
        manifest = json.loads(old.read("BUILD_MANIFEST.json"))
        readme = old.read("README.md").decode()
        old_entries = {entry.filename: (entry.CRC, entry.file_size) for entry in old.infolist()}
    for entry in manifest["files"]:
        if entry["path"] in files:
            entry.update(report["files"][entry["path"]])
    manifest["build_id"] = BUILD
    manifest["hyper_max_native_versus_results"] = [
        logs["com-01"]["results_field"], logs["com-10"]["results_field"]]
    manifest["hyper_max_repair_verification"] = logs
    shutil.copyfile(args.old_part1, full)
    with TemporaryDirectory() as folder:
        staging = Path(folder)
        for name, path in files.items():
            (staging / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, staging / name)
        (staging / "BUILD_MANIFEST.json").write_text(json.dumps(manifest, indent=2) + "\n")
        readme += "\nPart 1 includes HYPER MAX Repair 1. Parts 2 and 3 can be reused.\n"
        (staging / "README.md").write_text(readme)
        subprocess.run(["zip", "-q", str(full), "--", *files, "README.md", "BUILD_MANIFEST.json"],
                       cwd=staging, check=True)
    updates = {*files, "README.md", "BUILD_MANIFEST.json"}
    with ZipFile(hotfix) as repair, ZipFile(full) as collection:
        assert repair.testzip() is None and collection.testzip() is None
        assert set(collection.namelist()) == set(old_entries)
        for info in collection.infolist():
            if info.filename not in updates:
                assert (info.CRC, info.file_size) == old_entries[info.filename]
        for name, expected in report["files"].items():
            for archive in (repair, collection):
                assert sha256(archive.read(name)).hexdigest() == expected["sha256"]
    print(json.dumps({p.name: record(p) for p in (hotfix, full)},indent=2))


if __name__ == "__main__":
    main()
