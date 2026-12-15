#!/usr/bin/env python3
"""Authenticate an Alpha Anthology source record and compare a source tree."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path, PurePosixPath
import re
import sys


FORMAT = "alpha-anthology-source-provenance-v1"
CHECKOUT_FORMAT = "alpha-anthology-source-checkout-v2"
PROOF_NAME = "SOURCE_PROVENANCE.json"


def signed_bytes(statement):
    return json.dumps(statement, sort_keys=True, ensure_ascii=True,
                      allow_nan=False, separators=(",", ":")).encode("ascii")


def source_hash(data):
    """Normalize CRLF in UTF-8 text so Git checkout settings preserve matches."""
    if b"\0" not in data:
        try:
            data.decode("utf-8")
        except UnicodeDecodeError:
            pass
        else:
            data = data.replace(b"\r\n", b"\n")
    return sha256(data).hexdigest()


def unique_fields(pairs):
    fields = dict(pairs)
    if len(fields) != len(pairs):
        raise ValueError("The source record contains duplicate fields")
    return fields


def read_statement(proof, expected_fingerprint):
    from cryptography.exceptions import InvalidSignature
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey

    record = json.loads(proof.read_bytes(), object_pairs_hook=unique_fields)
    statement = record["statement"]
    if statement["format"] not in (FORMAT, CHECKOUT_FORMAT):
        raise ValueError("Unsupported source record format")
    public_key = bytes.fromhex(record["ed25519_public_key"])
    fingerprint = sha256(public_key).hexdigest()
    if fingerprint != expected_fingerprint:
        raise ValueError(f"The signing key differs from the trusted fingerprint. Received {fingerprint}")
    try:
        Ed25519PublicKey.from_public_bytes(public_key).verify(
            bytes.fromhex(record["ed25519_signature"]), signed_bytes(statement)
        )
    except InvalidSignature as error:
        raise ValueError("The source record has an invalid Ed25519 signature") from error
    return statement


def compare_tree(root, files):
    if not isinstance(files, dict) or not files:
        raise ValueError("The signed file inventory is empty or invalid")
    changed = []
    missing = []
    for name, digest in sorted(files.items()):
        relative = PurePosixPath(name)
        if not relative.parts or relative.is_absolute() or relative.as_posix() != name \
                or ".." in relative.parts or "\\" in name or ":" in name:
            raise ValueError(f"Invalid signed source path {name!r}")
        path = root.joinpath(*relative.parts)
        resolved = path.resolve()
        if resolved != path:
            changed.append(name)
        elif not path.is_file():
            missing.append(name)
        elif source_hash(path.read_bytes()) != digest:
            changed.append(name)
    return changed, missing


def checkout_digest(root):
    files = {}
    for folder, directories, names in os.walk(root):
        directory = Path(folder)
        if directory == root and ".git" in directories:
            directories.remove(".git")
        for name in directories:
            if (directory / name).is_symlink():
                raise ValueError(f"Unexpected symlink {directory / name}")
        for name in names:
            path = directory / name
            relative = path.relative_to(root).as_posix()
            if relative in (".git", PROOF_NAME):
                continue
            if path.is_symlink() or not path.is_file():
                raise ValueError(f"Unexpected source entry {relative}")
            files[relative] = source_hash(path.read_bytes())
    return sha256(signed_bytes(files)).hexdigest(), len(files)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="Root of the source tree to compare")
    parser.add_argument("--proof", type=Path, help="Independently retained signed source record")
    parser.add_argument("--fingerprint", required=True,
                        help="Trusted SHA-256 fingerprint of the raw Ed25519 public key")
    args = parser.parse_args(argv)
    fingerprint = args.fingerprint.lower()
    if re.fullmatch(r"[0-9a-f]{64}", fingerprint) is None:
        parser.error("--fingerprint must contain 64 hexadecimal digits")
    root = args.source.resolve()
    if not root.is_dir():
        parser.error("source must be an extracted source directory")
    try:
        statement = read_statement(args.proof or root / PROOF_NAME, fingerprint)
        if statement["format"] == CHECKOUT_FORMAT:
            digest, count = checkout_digest(root)
            if digest != statement["sha256"] or count != statement["file_count"]:
                raise ValueError(f"Checkout digest and file count differ from the signed record. Found {count} files.")
        else:
            files = statement["files"]
            changed, missing = compare_tree(root, files)
    except ModuleNotFoundError as error:
        if error.name != "cryptography":
            raise
        print("Install the verification dependency with python -m pip install cryptography.", file=sys.stderr)
        return 2
    except (OSError, RuntimeError, ValueError, TypeError, KeyError) as error:
        print(f"Source verification failed. {error}", file=sys.stderr)
        return 2
    print(f"Verified signature for {statement['project']} {statement['release']}")
    print(f"Project integration credit to {statement['credit']}")
    if statement["format"] == CHECKOUT_FORMAT:
        print(f"Signed checkout digest matched across {count} files")
        return 0
    print(f"Signed files matched {len(files) - len(changed) - len(missing)}/{len(files)}")
    for name in changed:
        print(f"Changed {name}")
    for name in missing:
        print(f"Missing {name}")
    return int(bool(changed or missing))


if __name__ == "__main__":
    sys.exit(main())
