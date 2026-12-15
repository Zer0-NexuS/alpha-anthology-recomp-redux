#!/usr/bin/env python3
"""Generate reference notes from an explicit, game-specific register profile.

This does not discover register mappings or translate instructions. An optional
donor hash check proves source identity, not semantic equivalence.
"""
import argparse
import hashlib
import json
from pathlib import Path


def number(value):
    if isinstance(value, bool):
        raise ValueError("Boolean is not an address or count")
    return int(value, 0) if isinstance(value, str) else int(value)


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def generate(profile, donor=None):
    if profile.get("schema_version") != 1:
        raise ValueError("Expected schema_version 1")
    state = profile["register_state"]
    title = profile["name"]
    expected_hash = profile.get("source", {}).get("sha256")
    identity = "Donor identity was not checked during this generation."
    if donor is not None:
        actual_hash = digest(donor)
        if not expected_hash:
            raise ValueError("Profile has no source sha256 to check")
        if actual_hash != expected_hash:
            raise ValueError("Donor SHA-256 does not match the profile")
        identity = "Donor SHA-256 matches the profile; this is an identity check only."
    rows = []
    addresses = set()
    names = set()

    def add(name, address, width, meaning):
        if name in names or address in addresses:
            raise ValueError("Duplicate register name or storage address")
        if width not in (8, 16, 32, 64, 128) or address < 0:
            raise ValueError("Invalid register width or address")
        names.add(name)
        addresses.add(address)
        rows.append(f"| `{name}` | `0x{address:08X}` | {width} | {meaning} |")

    for group in state["groups"]:
        count = number(group["count"])
        stride = number(group["stride_bytes"])
        width = number(group["width_bits"])
        base = number(group["base"])
        if not 1 <= count <= 32 or stride < width // 8:
            raise ValueError("Invalid register group count or stride")
        for index in range(count):
            add(f"{group['prefix']}{index}", base + index * stride, width,
                group.get("meaning", "Profile-defined stored state"))
    for scalar in state.get("scalars", []):
        add(scalar["name"], number(scalar["address"]),
            number(scalar["width_bits"]), scalar["meaning"])
    lines = [f"# {title}: stored 68k state reference", "",
             f"Profile status: **{profile['status']}**.", "", identity, "",
             "These addresses are locations in the donor runtime's address space.",
             "They are not physical CPS2 register addresses or permanent mappings",
             "from architectural MIPS registers to 68000 registers.", "",
             f"Source state byte order: `{state['endian']}`.", "",
             "| Recovered state | Donor storage address | Width in bits | Meaning |",
             "|---|---|---:|---|", *rows, "", "## Evidence", ""]
    lines.extend(f"- {item}" for item in profile.get("evidence", []))
    lines.extend(["", "## Translation obligations", ""])
    lines.extend(f"- {item}" for item in state.get("obligations", []))
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", type=Path)
    parser.add_argument("--donor", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    try:
        result = generate(json.loads(args.profile.read_text()), args.donor)
        if args.output:
            args.output.write_text(result, encoding="utf-8")
        else:
            print(result, end="")
    except (ValueError, KeyError, TypeError, OSError) as error:
        parser.exit(2, f"register-map generation failed: {error}\n")


if __name__ == "__main__":
    main()
