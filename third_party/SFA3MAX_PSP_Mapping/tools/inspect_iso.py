#!/usr/bin/env python3
"""Inspect/extract this SFA3 MAX ISO without third-party Python packages.

PAC extraction preserves bytes and numeric tags; it does not claim to decode
sprites, translate game code, or produce a playable Dreamcast image.
"""
import argparse
import collections
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import struct

SECTOR = 2048


def sha(data):
    return hashlib.sha256(data).hexdigest()


def bounded(data, offset, size):
    if offset < 0 or size < 0 or offset + size > len(data):
        raise ValueError(f"range outside data: {offset:#x}+{size:#x}")
    return data[offset:offset + size]


def write_json(path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(obj, indent=2) + "\n")


class Iso:
    def __init__(self, path):
        self.path = path
        self.fp = path.open("rb")
        self.size = path.stat().st_size
        self.entries = []
        self.visited = set()
        pvd = self.read(16 * SECTOR, SECTOR)
        if pvd[:7] != b"\x01CD001\x01":
            raise ValueError("expected ISO9660 primary volume descriptor")
        if struct.unpack_from("<H", pvd, 128)[0] != SECTOR:
            raise ValueError("only 2048-byte sectors supported")
        self.volume = pvd[40:72].decode("ascii").rstrip()
        self.walk(struct.unpack_from("<I", pvd, 158)[0],
                  struct.unpack_from("<I", pvd, 166)[0], "")

    def read(self, offset, size):
        if offset < 0 or size < 0 or offset + size > self.size:
            raise ValueError("extent outside ISO")
        self.fp.seek(offset)
        data = self.fp.read(size)
        if len(data) != size:
            raise ValueError("short ISO read")
        return data

    def walk(self, lba, size, parent):
        if lba in self.visited:
            raise ValueError("cyclic or aliased directory")
        self.visited.add(lba)
        data = self.read(lba * SECTOR, size)
        pos = 0
        names = set()
        while pos < size:
            length = data[pos]
            if length == 0:
                pos = (pos // SECTOR + 1) * SECTOR
                continue
            record = bounded(data, pos, length)
            if length < 34 or 33 + record[32] > length:
                raise ValueError("invalid directory record")
            pos += length
            raw_name = record[33:33 + record[32]]
            if raw_name in (b"\x00", b"\x01"):
                continue
            name = raw_name.decode("ascii").split(";", 1)[0]
            if name in ("", ".", "..") or "/" in name or "\\" in name:
                raise ValueError("unsafe filename")
            if name in names or record[25] & 0x80:
                raise ValueError("duplicate name or unsupported multi-extent file")
            names.add(name)
            extent, length = (struct.unpack_from("<I", record, x)[0] for x in (2, 10))
            if (extent != struct.unpack_from(">I", record, 6)[0] or
                    length != struct.unpack_from(">I", record, 14)[0]):
                raise ValueError("ISO byte-order copies disagree")
            if extent * SECTOR + length > self.size:
                raise ValueError("file extends beyond ISO")
            entry = dict(path=parent + "/" + name, lba=extent,
                         size=length, directory=bool(record[25] & 2))
            self.entries.append(entry)
            if entry["directory"]:
                self.walk(extent, length, entry["path"])


def parse_sfo(data):
    magic, version, keys, values, count = struct.unpack_from("<5I", data)
    if magic != 0x46535000:
        raise ValueError("invalid SFO")
    result = {}
    for i in range(count):
        key, fmt, length, maximum, offset = struct.unpack(
            "<HHIII", bounded(data, 20 + 16 * i, 16))
        tail = bounded(data, keys + key, len(data) - keys - key)
        name = tail.split(b"\0", 1)[0].decode("utf-8")
        value = bounded(data, values + offset, length)
        result[name] = (struct.unpack("<I", value)[0] if fmt == 0x404
                        else value.rstrip(b"\0").decode("utf-8"))
    return result


def pac_members(data):
    count, declared_size = struct.unpack("<II", bounded(data, 0, 8))
    if not 0 < count <= 255 or 8 + 8 * count > SECTOR:
        raise ValueError("invalid PAC directory size")
    # This field covers the padded data area, excluding the directory sector.
    if declared_size + SECTOR != len(data):
        raise ValueError("PAC declared size mismatch")
    offset = SECTOR
    records = []
    for i in range(count):
        tag, size = struct.unpack("<II", bounded(data, 8 + i * 8, 8))
        payload = bounded(data, offset, size)
        records.append(dict(index=i, tag=f"0x{tag:08x}", offset=offset,
                            size=size, sha256=sha(payload),
                            magic_hex=payload[:16].hex()))
        offset += (size + SECTOR - 1) // SECTOR * SECTOR
    if offset != len(data):
        raise ValueError("PAC members do not account for entire file")
    return records


def nid_names(pspsdk):
    result = {}
    if pspsdk:
        for path in sorted(pspsdk.rglob("*.S")):
            for lib, nid, name in re.findall(
                    r'IMPORT_FUNC\s+"([^"]+)",\s*(0x[\da-fA-F]+),\s*(\w+)',
                    path.read_text(errors="replace")):
                result[(lib, int(nid, 16))] = name
    return result


def inspect_elf(data, symbols):
    if data[:6] != b"\x7fELF\x01\x01":
        raise ValueError("expected little-endian ELF32 BOOT.BIN")
    header = struct.unpack_from("<HHIIIIIHHHHHH", data, 16)
    kind, machine, _, entry, phoff, shoff, flags, _, phsize, phnum, shsize, shnum, stridx = header
    if machine != 8 or phsize != 32 or shsize != 40:
        raise ValueError("unexpected ELF format")
    sections = [struct.unpack("<10I", bounded(data, shoff + i * shsize, shsize))
                for i in range(shnum)]
    string_section = sections[stridx]
    names = bounded(data, string_section[4], string_section[5])
    section_map = {}
    section_list = []
    for s in sections:
        name = names[s[0]:].split(b"\0", 1)[0].decode("ascii")
        section_map[name] = s
        section_list.append(dict(name=name, type=s[1], address=s[3],
                                 file_offset=s[4], size=s[5]))
    segments = [struct.unpack("<8I", bounded(data, phoff + i * phsize, phsize))
                for i in range(phnum)]

    def address(addr, size):
        for p in segments:
            if p[0] == 1 and p[2] <= addr and addr + size <= p[2] + p[4]:
                return bounded(data, p[1] + addr - p[2], size)
        raise ValueError(f"unmapped file-backed address {addr:#x}")

    imports = []
    stub = section_map[".lib.stub"]
    cursor = stub[4]
    while cursor < stub[4] + stub[5]:
        name, ver, attr, words, variables, count, nids, funcs = struct.unpack(
            "<IHHBBHII", bounded(data, cursor, 20))
        if words < 5 or variables:
            raise ValueError("unsupported import descriptor")
        lib = address(name, 100).split(b"\0", 1)[0].decode("ascii")
        ids = struct.unpack(f"<{count}I", address(nids, count * 4))
        imports.append(dict(library=lib, function_count=count,
                            functions=[dict(nid=f"0x{nid:08x}",
                                            name=symbols.get((lib, nid)),
                                            stub_address=funcs + i * 8)
                                       for i, nid in enumerate(ids)]))
        cursor += words * 4
    resident = max(p[2] + p[5] for p in segments if p[0] == 1)
    return dict(sha256=sha(data), machine="PSP MIPS", elf_type=f"0x{kind:x}",
                entry=entry, flags=f"0x{flags:x}", text_bytes=section_map[".text"][5],
                bss_bytes=section_map[".bss"][5], resident_span_bytes=resident,
                resident_span_mib=resident / 1048576,
                additional_heap_stack_and_assets_included=False,
                import_libraries=len(imports),
                import_functions=sum(x["function_count"] for x in imports),
                imports=imports, sections=section_list)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--extract", type=Path, help="extract game files and PAC members here")
    parser.add_argument("--pspsdk", type=Path, help="optional PSPSDK source to resolve import names")
    args = parser.parse_args()
    iso = Iso(args.iso)
    files, pacs, meta, executable = [], [], {}, None
    symbols = nid_names(args.pspsdk)
    for original in iso.entries:
        if original["directory"]:
            continue
        e = dict(original)
        data = iso.read(e["lba"] * SECTOR, e["size"])
        e["sha256"] = sha(data)
        files.append(e)
        excluded = "/SYSDIR/UPDATE/" in e["path"] or e["path"].endswith("/dummy.bin")
        if args.extract and not excluded:
            dest = args.extract / "iso" / e["path"].lstrip("/")
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
        if e["path"].endswith(".pac"):
            members = pac_members(data)
            pacs.append(dict(path=e["path"], size=e["size"], sha256=e["sha256"], members=members))
            if args.extract:
                dest = args.extract / "pac" / PurePosixPath(e["path"]).stem
                dest.mkdir(parents=True, exist_ok=True)
                for m in members:
                    name = f'{m["index"]:03}_{m["tag"][2:]}.bin'
                    (dest / name).write_bytes(bounded(data, m["offset"], m["size"]))
        elif e["path"] == "/PSP_GAME/PARAM.SFO":
            meta = parse_sfo(data)
        elif e["path"] == "/PSP_GAME/SYSDIR/BOOT.BIN":
            executable = inspect_elf(data, symbols)
    with args.iso.open("rb") as fp:
        image_sha = hashlib.file_digest(fp, "sha256").hexdigest()
    summary = dict(source_name=args.iso.name, sha256=image_sha, size_bytes=iso.size,
                   volume=iso.volume, metadata=meta, file_count=len(files),
                   file_bytes=sum(e["size"] for e in files), pac_count=len(pacs),
                   pac_members=sum(len(p["members"]) for p in pacs),
                   file_extensions=dict(collections.Counter(PurePosixPath(e["path"]).suffix for e in files)),
                   playable_dreamcast_build=False)
    write_json(args.out / "iso_summary.json", summary)
    write_json(args.out / "iso_files.json", files)
    write_json(args.out / "pac_manifest.json", pacs)
    write_json(args.out / "psp_executable.json", executable)
    iso.fp.close()
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
