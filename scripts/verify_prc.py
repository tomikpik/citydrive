#!/usr/bin/env python3
"""Check the database header and resource directory of a Palm OS application."""
import argparse
import struct
from pathlib import Path


def validate(data: bytes, name: str, creator: str) -> list:
    if len(data) < 78:
        raise ValueError("truncated Palm database header")
    dbname = data[:32].split(b"\0", 1)[0].decode("ascii")
    attributes = struct.unpack_from(">H", data, 32)[0]
    dbtype = data[60:64]
    crid = data[64:68]
    next_list = struct.unpack_from(">I", data, 72)[0]
    count = struct.unpack_from(">H", data, 76)[0]
    end = 78 + 10 * count

    if dbname != name or crid != creator.encode("ascii") or dbtype != b"appl":
        raise ValueError(f"unexpected database identity: {dbname}, {dbtype!r}, {crid!r}")
    if not (attributes & 1):
        raise ValueError("not a resource database")
    if next_list or end > len(data):
        raise ValueError("invalid or unsupported resource directory")

    resources = []
    for i in range(count):
        kind, ident, offset = struct.unpack_from(">4sHI", data, 78 + 10 * i)
        if not end <= offset < len(data):
            raise ValueError(f"invalid offset for {kind!r}:{ident}")
        resources.append((kind, ident, offset))
    for (kind, ident, offset), after in zip(resources, [r[2] for r in resources[1:]] + [len(data)]):
        if after - offset > 65505:             # what a chunk of Palm OS holds: the installation would fail
            raise ValueError(f"{kind!r}:{ident} is too long: {after - offset} bytes")
    keys = {(kind, ident) for kind, ident, _ in resources}
    if len(keys) != count:
        raise ValueError("duplicate resources")
    for required in [(b"code", 0), (b"code", 1)]:
        if required not in keys:
            raise ValueError(f"missing executable resource {required}")
    if not any(kind == b"tFRM" for kind, _, _ in resources):
        raise ValueError("missing form resource")
    return resources


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prc", type=Path)
    parser.add_argument("--name", required=True)
    parser.add_argument("--creator", required=True)
    args = parser.parse_args()
    try:
        data = args.prc.read_bytes()
        resources = validate(data, args.name, args.creator)
    except (OSError, ValueError, UnicodeError) as exc:
        parser.exit(1, f"PRC validation failed: {exc}\n")
    print(f"OK: {args.prc} ({len(data)} bytes, {len(resources)} resources, {args.creator})")


if __name__ == "__main__":
    main()
