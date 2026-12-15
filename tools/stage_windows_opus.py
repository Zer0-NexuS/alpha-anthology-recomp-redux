"""Stage the pinned Windows Opus decoder and validate its local DLL imports."""

import argparse
import json
from pathlib import Path
import shutil

from prepare_handheld_runtime import pe_imports, sha


ROOT = Path(__file__).resolve().parents[1]
DECODER = "libopus-0.dll"
STACK_RUNTIME = "libssp-0.dll"
# LoadLibraryExW searches the decoder's own directory and Windows System32.
WINDOWS_SYSTEM_DLLS = {"advapi32.dll", "kernel32.dll", "msvcrt.dll"}


def audit_codec_directory(directory):
    local = {file.name.lower(): file for file in directory.iterdir() if file.is_file()}
    imports = {}
    pending = [DECODER]
    while pending:
        module = pending.pop()
        if module in imports:
            continue
        if module not in local:
            raise ValueError(f"Missing Windows Opus dependency {directory / module}")
        dependencies = sorted({name.lower() for name in pe_imports(local[module])})
        imports[module] = dependencies
        pending.extend(name for name in dependencies if name not in WINDOWS_SYSTEM_DLLS)
    return imports


def pinned_codec_files():
    receipt = json.loads((ROOT / "evidence/handheld_runtime_assets.json").read_text())
    expected = {file["path"]: file for file in receipt["files"]}
    vendor = ROOT / "cache/handheld/portable"
    sources = {}
    for name in (DECODER, STACK_RUNTIME):
        source = vendor / name
        record = expected[name]
        if source.stat().st_size != record["bytes"] or sha(source) != record["sha256"]:
            raise ValueError(f"Windows Opus runtime differs from the retained package: {source}")
        sources[name] = source
    return sources


def stage_codec_directory(directory):
    sources = pinned_codec_files()
    directory.mkdir(parents=True, exist_ok=True)
    for name, source in sources.items():
        target = directory / name
        if target.exists() and sha(target) == sha(source):
            continue
        temporary = target.with_suffix(".dll.staging")
        shutil.copyfile(source, temporary)
        temporary.replace(target)
    return audit_codec_directory(directory)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directories", nargs="+", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    operation = audit_codec_directory if args.check else stage_codec_directory
    print(json.dumps({str(directory): operation(directory) for directory in args.directories}, indent=2))


if __name__ == "__main__":
    main()
