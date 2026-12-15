"""Publish the missing Windows Opus dependency without changing the player."""

import argparse
import json
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile

from stage_windows_opus import DECODER, STACK_RUNTIME, audit_codec_directory, pinned_codec_files, sha


EDITIONS = ("hyper", "hyper-max")
HOTFIX = "HYPER_Opus_Windows_x64_Hotfix.zip"


def codec_path(edition):
    return Path("data") / edition / "audio/codecs"


def licenses_from(directory):
    return {
        Path("licenses/GCC-COPYING3.txt"): directory / "GCC-COPYING3",
        Path("licenses/GCC-Runtime-Library-Exception.txt"): directory / "GCC-COPYING.RUNTIME",
    }


def runtime_record(path, volume):
    return {"bytes": path.stat().st_size, "sha256": sha(path), "archive": volume}


def check_archive(package, editions, sources, manifest=None):
    with ZipFile(package) as archive, TemporaryDirectory() as scratch:
        if archive.testzip() is not None:
            raise ValueError(f"Bad CRC in {package}")
        if len(set(archive.namelist())) != len(archive.namelist()):
            raise ValueError(f"Duplicate path in {package}")
        out = Path(scratch)
        for edition in editions:
            codec = codec_path(edition)
            for name, donor in sources.items():
                archive.extract((codec / name).as_posix(), out)
                if sha(out / codec / name) != sha(donor):
                    raise ValueError(f"Codec differs in {package}: {codec / name}")
            audit_codec_directory(out / codec)
        if manifest:
            records = json.loads(archive.read(manifest))["files"]
            if isinstance(records, list):
                records = {row["path"]: row for row in records}
            for edition in editions:
                name = (codec_path(edition) / STACK_RUNTIME).as_posix()
                expected = runtime_record(sources[STACK_RUNTIME], package.name)
                if any(records[name].get(key) != value for key, value in expected.items()):
                    raise ValueError(f"Missing or incorrect dependency manifest record: {name}")


def update_release(original, out, editions, manifest, sources, licenses):
    target = out / original.name
    additions = {codec_path(edition) / STACK_RUNTIME: sources[STACK_RUNTIME] for edition in editions}
    additions.update(licenses)
    with ZipFile(original) as archive:
        data = json.loads(archive.read(manifest))
    records = data["files"]
    if isinstance(records, list):
        by_path = {row["path"]: row for row in records}
        for name, path in additions.items():
            by_path[name.as_posix()] = {"path": name.as_posix(), **runtime_record(path, target.name)}
        data["files"] = list(by_path.values())
    else:
        for name, path in additions.items():
            records[name.as_posix()] = runtime_record(path, target.name)
    data["windows_opus_audio_dependency_fix"] = True
    shutil.copyfile(original, target)
    with TemporaryDirectory(dir=out) as scratch:
        stage = Path(scratch)
        for name, source in additions.items():
            path = stage / name
            path.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, path)
        (stage / manifest).write_text(json.dumps(data, indent=2) + "\n")
        subprocess.run(
            ["zip", "-q", str(target), manifest, *(name.as_posix() for name in additions)],
            cwd=stage, check=True,
        )
    check_archive(target, editions, sources, manifest)
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("player", "collection", "licenses", "out"):
        parser.add_argument("--" + name, type=Path, required=True)
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    sources = pinned_codec_files()
    licenses = licenses_from(args.licenses)
    target = out / HOTFIX
    with ZipFile(target, "w", ZIP_DEFLATED) as archive:
        for edition in EDITIONS:
            archive.write(sources[STACK_RUNTIME], (codec_path(edition) / STACK_RUNTIME).as_posix())
        for name, source in licenses.items():
            archive.write(source, name.as_posix())
        archive.writestr(
            "HYPER_Opus_Hotfix.txt",
            "Close Alpha Anthology. Extract this ZIP into the folder containing AlphaAnthology.exe.\r\n"
            "It supplies the Opus runtime for standard HYPER and HYPER MAX.\r\n"
            "Start the same game executable again after extraction.\r\n",
        )
    with ZipFile(target) as archive, TemporaryDirectory() as scratch:
        stage = Path(scratch)
        archive.extractall(stage)
        for edition in EDITIONS:
            codec = stage / codec_path(edition)
            shutil.copyfile(sources[DECODER], codec / DECODER)
            audit_codec_directory(codec)
    player = update_release(args.player, out, ("hyper-max",), "HYPER_MAX_MANIFEST.json", sources, licenses)
    collection = update_release(args.collection, out, EDITIONS, "BUILD_MANIFEST.json", sources, licenses)
    print(json.dumps({path.name: runtime_record(path, path.name) for path in (target, player, collection)}, indent=2))


if __name__ == "__main__":
    main()
