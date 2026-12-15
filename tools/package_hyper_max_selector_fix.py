"""Update the Windows player and preserve the previously verified game payload."""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile

from package_hyper_opus_fix import EDITIONS, check_archive, codec_path, licenses_from, runtime_record
from stage_windows_opus import STACK_RUNTIME, pinned_codec_files, sha


BUILD = "Alpha-Anthology-Repair-6"
PLAYER = "AlphaAnthology.exe"
HOTFIX = "Alpha_Anthology_Repair_6_Windows_x64.zip"
FIGHTERS = {"Eagle", "Maki", "Yun", "Ingrid"}
HUMAN_PAIRS = {("Yun", "Eagle"), ("Eagle", "Yun"), ("Maki", "Ingrid"), ("Ingrid", "Maki")}
VISIBLE_MODES = ("NORMAL", "MAZI", "SAIKYO", "CLASSIC")
S_MODES = ("S-RED", "S-BLUE", "S-GREEN")


def require_verified_replays(evidence, executable):
    expected = {
        (display, p1, mode, p2, group[(i + 1) % len(group)])
        for group, displays in ((VISIBLE_MODES, ("4x3", "wide")), (S_MODES, ("wide",)))
        for display in displays for p1, p2 in HUMAN_PAIRS for i, mode in enumerate(group)
    }
    human = {(row["display"], row["p1"], row["mode1"], row["p2"], row["mode2"])
             for row in evidence["human_modes"]}
    if human != expected:
        raise ValueError("Incomplete two-player mode navigation and combat audit")
    for side in (1, 2):
        rows = [row for row in evidence["computer_modes"] if row["side"] == side]
        if {row["fighter"] for row in rows} != FIGHTERS or {row["human_mode"] for row in rows} != set(VISIBLE_MODES):
            raise ValueError(f"Incomplete mode audit with COM on P{side}")
    if not evidence["default_mode_replays_passed"] or not evidence["old_build_regression_reproduced"]:
        raise ValueError("Missing default mode replays or old-build mode freeze reproduction")
    sky = {(row["game"], row["display"]) for row in evidence["alpha2_sky"]
           if row["previous_rgb"] == [0, 0, 0] and row["restored_rgb"] == [34, 17, 153]}
    if sky != {(game, display) for game in ("alpha2", "zero2alpha") for display in ("4x3", "wide")}:
        raise ValueError("Incomplete Alpha 2 original sky verification")
    if evidence["windows_player_sha256"] != sha(executable):
        raise ValueError("Mode verification receipt references a different Windows player")


def check_player(executable):
    with executable.open("rb") as source:
        if source.read(2) != b"MZ":
            raise ValueError("Missing Windows executable header")
        source.seek(0x3C)
        offset, = struct.unpack("<I", source.read(4))
        source.seek(offset)
        if source.read(6) != b"PE\0\0\x64\x86":
            raise ValueError("Expected Windows x64")
    if BUILD.encode() not in executable.read_bytes():
        raise ValueError("Wrong Windows repair build")


def audit_player(archive, executable):
    with ZipFile(archive) as package, package.open(PLAYER) as packed_player:
        if hashlib.file_digest(packed_player, "sha256").hexdigest() != sha(executable):
            raise ValueError(f"Wrong executable in {archive.name}")


def update_release(original, out, executable, manifest_name, sources, editions, evidence):
    target = out / original.name
    with ZipFile(original) as previous:
        manifest = json.loads(previous.read(manifest_name))
        unchanged = {row.filename: (row.file_size, row.CRC) for row in previous.infolist()
                     if row.filename not in {PLAYER, manifest_name}}
    record = runtime_record(executable, target.name)
    if isinstance(manifest["files"], list):
        for item in manifest["files"]:
            if item["path"] == PLAYER:
                item.update(record)
                break
        else:
            raise ValueError("Existing collection manifest has no player")
    else:
        manifest["files"][PLAYER] = record
    manifest["build_id"] = BUILD
    manifest["hyper_max_mode_verification"] = {k: v for k, v in evidence.items() if k != "alpha2_sky"}
    manifest["alpha2_sky_verification"] = evidence["alpha2_sky"]
    if original.resolve() == target.resolve():
        raise ValueError("Write the updated release to a different directory")
    with TemporaryDirectory(dir=out) as scratch:
        stage = Path(scratch)
        try:
            (stage / PLAYER).hardlink_to(executable)
        except OSError:
            shutil.copyfile(executable, stage / PLAYER)
        (stage / manifest_name).write_text(json.dumps(manifest, indent=2) + "\n")
        subprocess.run(["zip", "-q", str(original.resolve()), PLAYER, manifest_name, "--out", str(target)],
                       cwd=stage, check=True)
    check_archive(target, editions, sources, manifest_name)
    audit_player(target, executable)
    with ZipFile(target) as after:
        remaining = {row.filename: (row.file_size, row.CRC) for row in after.infolist()
                     if row.filename not in {PLAYER, manifest_name}}
    if remaining != unchanged:
        raise ValueError(f"An existing payload changed in {target.name}")
    print(f"{target.name}: {len(unchanged)} unchanged files, x64 player and Opus modules verified")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("exe", "collection", "licenses", "evidence", "out"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--player", type=Path, help="Also refresh the separate HYPER MAX package")
    args = parser.parse_args()
    check_player(args.exe)
    evidence = json.loads(args.evidence.read_text())
    require_verified_replays(evidence, args.exe)
    sources = pinned_codec_files()
    args.out = args.out.resolve()
    args.out.mkdir(parents=True, exist_ok=True)
    hotfix = args.out / HOTFIX
    with ZipFile(hotfix, "w", ZIP_DEFLATED) as archive:
        archive.write(args.exe, PLAYER)
        for edition in EDITIONS:
            archive.write(sources[STACK_RUNTIME], (codec_path(edition) / STACK_RUNTIME).as_posix())
        for name, source in licenses_from(args.licenses).items():
            archive.write(source, name.as_posix())
        archive.writestr("Alpha_Anthology_Repair_6.txt",
                         "Close Alpha Anthology. Extract this ZIP into the folder containing AlphaAnthology.exe.\r\n"
                         "Allow replacement and launch AlphaAnthology.exe or Start_Alpha_Anthology.cmd.\r\n"
                         "Repair 6 restores the original sky in Alpha 2 and Zero 2 Alpha.\r\n"
                         "It restores mode selection for Eagle, Maki, Yun and Ingrid in HYPER MAX.\r\n"
                         "The selection and Opus repairs are included.\r\n")
    audit_player(hotfix, args.exe)
    with ZipFile(hotfix) as archive:
        if archive.testzip() is not None:
            raise ValueError("Hotfix CRC failed")
        for edition in EDITIONS:
            name = (codec_path(edition) / STACK_RUNTIME).as_posix()
            if archive.read(name) != sources[STACK_RUNTIME].read_bytes():
                raise ValueError(f"Hotfix Opus runtime differs for {edition}")
    print(f"{HOTFIX}: x64 player and both Opus runtime placements verified", flush=True)
    if args.player:
        update_release(args.player, args.out, args.exe, "HYPER_MAX_MANIFEST.json", sources, ("hyper-max",), evidence)
    update_release(args.collection, args.out, args.exe, "BUILD_MANIFEST.json", sources, EDITIONS, evidence)


if __name__ == "__main__":
    main()
