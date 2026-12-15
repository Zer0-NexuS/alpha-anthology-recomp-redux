#!/usr/bin/env python3
"""Prepare the pinned, unmodified PPSSPP debugging oracle (never a game backend)."""
import argparse
import configparser
import hashlib
import io
import json
from pathlib import Path
import tarfile
import subprocess
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
PIN = "a21c3f379f22b94b5e6e5d500607fdc05635604f"
ARCHIVE_SHA256 = "6e1a4a85f35b534d99de412ee7b9724df46806f77149d4c7fd83b4b834ac22bc"
SOURCE = ROOT / "build/ppsspp-reference-source" / ("ppsspp-" + PIN)
REQUIRED = {
    "ext/armips", "ext/glslang", "ext/SPIRV-Cross", "ext/cpu_features",
    "ext/rapidjson", "ext/rcheevos", "ext/libchdr", "ext/lua",
    "ext/aemu_postoffice", "ext/OpenXR-SDK", "ext/miniupnp",
}


def get(url):
    req = urllib.request.Request(url, headers={"User-Agent": "Alpha-Anthology-reference-toolchain"})
    with urllib.request.urlopen(req, timeout=90) as response:
        return response.read()


def extract(data, target):
    target.mkdir(parents=True, exist_ok=True)
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:gz") as archive:
        for member in archive:
            parts = Path(member.name).parts[1:]
            if not parts:
                continue
            if ".." in parts:
                raise RuntimeError("Unexpected archive path: " + member.name)
            member.name = str(Path(*parts))
            if member.islnk():
                member.linkname = str(Path(*Path(member.linkname).parts[1:]))
            # Python's data filter bounds relative symlinks to this target.
            archive.extract(member, target, filter="data")


def hydrate(repo, pin, target, selected=None):
    stamp = target / ".alpha-oracle-pin"
    if not stamp.exists() or stamp.read_text().strip() != pin:
        data = get(f"https://codeload.github.com/{repo}/tar.gz/{pin}")
        extract(data, target)
        stamp.write_text(pin + "\n")
        receipts.append({"repository": repo, "commit": pin,
                         "archive_sha256": hashlib.sha256(data).hexdigest(),
                         "path": str(target.relative_to(ROOT))})
        print("Prepared", repo, pin, len(data), "bytes", flush=True)
    gm = target / ".gitmodules"
    if not gm.exists():
        return
    config = configparser.ConfigParser()
    config.read(gm)
    tree_path = target / ".alpha-oracle-tree.json"
    if tree_path.exists():
        tree = json.loads(tree_path.read_text())
    else:
        tree = json.loads(get(f"https://api.github.com/repos/{repo}/git/trees/{pin}?recursive=1"))
        if tree.get("truncated"):
            raise RuntimeError("Incomplete pinned Git tree")
        tree_path.write_text(json.dumps(tree))
    pins = {entry["path"]: entry["sha"] for entry in tree["tree"] if entry["mode"] == "160000"}
    for section in config.sections():
        path = config[section]["path"]
        if selected is not None and path not in selected:
            continue
        url = config[section]["url"]
        if not url.startswith("https://github.com/"):
            raise RuntimeError("Unsupported submodule URL: " + url)
        child_repo = url.removeprefix("https://github.com/").removesuffix(".git")
        hydrate(child_repo, pins[path], target / path)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", action="store_true")
    parser.add_argument("--jobs", type=int, default=5)
    args = parser.parse_args()
    archive = ROOT / "build/ppsspp-pinned.tar.gz"
    if not archive.exists():
        archive.parent.mkdir(parents=True, exist_ok=True)
        archive.write_bytes(get(f"https://codeload.github.com/hrydgard/ppsspp/tar.gz/{PIN}"))
    if hashlib.sha256(archive.read_bytes()).hexdigest() != ARCHIVE_SHA256:
        raise RuntimeError("Pinned PPSSPP archive checksum mismatch")
    if not (SOURCE / "CMakeLists.txt").exists():
        extract(archive.read_bytes(), SOURCE)
    (SOURCE / ".alpha-oracle-pin").write_text(PIN + "\n")
    tree_cache = ROOT / "build/ppsspp_font_pin.json"
    if tree_cache.exists():
        existing_tree = json.loads(tree_cache.read_text())
        (SOURCE / ".alpha-oracle-tree.json").write_text(json.dumps({"tree": existing_tree["files"]}))
    receipts = []
    hydrate("hrydgard/ppsspp", PIN, SOURCE, REQUIRED)
    # This upstream revision's Linux platform header enables GL even when
    # CMake NO_OPENGL excludes its implementation. Honor that build option in
    # a forced include; upstream CPU/HLE/software-GPU files remain untouched.
    header = ROOT / "build/ppsspp-reference-software.h"
    header_text = ('#pragma once\n#include "' + str(SOURCE / "ppsspp_config.h")
                   + '"\n#undef PPSSPP_API_ANY_GL\n')
    if not header.exists() or header.read_text() != header_text:
        header.write_text(header_text)
    receipt_path = ROOT / "evidence/ppsspp_reference_toolchain.json"
    prior = json.loads(receipt_path.read_text()) if receipt_path.exists() else {}
    combined = {entry["repository"]: entry for entry in prior.get("submodules", [])}
    combined.update({entry["repository"]: entry for entry in receipts})
    receipt_path.write_text(json.dumps({"commit": PIN, "archive_sha256": ARCHIVE_SHA256,
        "purpose": "Unmodified emulator oracle for native recompiler validation",
        "build_configuration": "NO_OPENGL with forced header undefining PPSSPP_API_ANY_GL; upstream sources unchanged",
        "submodules": list(combined.values())}, indent=2) + "\n")
    print(SOURCE)
    if args.build:
        cmake = ROOT / "build/host-tools/cmake/data/bin/cmake"
        cmake_cmd = str(cmake) if cmake.exists() else "cmake"
        build = ROOT / "build/ppsspp-reference"
        flags = "-include " + str(header)
        subprocess.run([cmake_cmd, "-S", str(SOURCE), "-B", str(build),
            "-DCMAKE_BUILD_TYPE=Release", "-DHEADLESS=ON", "-DHEADLESS_CROSS=ON",
            "-DATLAS_TOOL=OFF", "-DUNITTEST=OFF", "-DNO_OPENGL=ON", "-DARM_NO_VULKAN=ON",
            "-DUSE_DISCORD=OFF", "-DUSE_MINIUPNPC=OFF", "-DUSE_SYSTEM_ZSTD=ON",
            "-DUSE_SYSTEM_LIBPNG=OFF", "-DUSE_SYSTEM_LIBZIP=OFF", "-DUSE_SYSTEM_RAPIDJSON=OFF",
            "-DUSE_SYSTEM_FFMPEG=OFF", "-DUSE_FFMPEG=ON", "-DCMAKE_DISABLE_FIND_PACKAGE_CURL=TRUE",
            "-DCMAKE_C_FLAGS=" + flags, "-DCMAKE_CXX_FLAGS=" + flags], check=True)
        subprocess.run([cmake_cmd, "--build", str(build), "--target", "PPSSPPHeadless",
                        "-j", str(args.jobs)], check=True)
