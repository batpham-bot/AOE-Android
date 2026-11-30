#!/usr/bin/env python3
"""Inspect and extract Age of Empires I Genie DRS archives.

Usage:
  python aoe_drs_tool.py list graphics.drs
  python aoe_drs_tool.py extract graphics.drs output_dir --type 'slp '
  python aoe_drs_tool.py extract Interfac.drs output_dir --id 50500
"""
import argparse
import json
import sys
import struct
from pathlib import Path

HEADER = struct.Struct("<40s4s12sII")
TABLE = struct.Struct("<4sII")
ENTRY = struct.Struct("<III")


def parse(path):
    data = Path(path).read_bytes()
    if len(data) < HEADER.size:
        raise ValueError("File is shorter than a DRS header")
    copyright_, version, archive_type, table_count, first_file = HEADER.unpack_from(data)
    if table_count > 4096:
        raise ValueError(f"Unreasonable table count: {table_count}")
    tables = []
    pos = HEADER.size
    for i in range(table_count):
        if pos + TABLE.size > len(data):
            raise ValueError(f"Table header {i} is outside file bounds")
        ext, offset, count = TABLE.unpack_from(data, pos)
        pos += TABLE.size
        if count > 10_000_000 or offset + count * ENTRY.size > len(data):
            raise ValueError(f"Invalid table bounds for {ext!r}: offset={offset}, count={count}")
        entries = []
        for j in range(count):
            rid, roff, size = ENTRY.unpack_from(data, offset + j * ENTRY.size)
            if roff > len(data) or size > len(data) - roff:
                raise ValueError(f"Resource {rid} in {ext!r} exceeds archive bounds")
            entries.append({"id": rid, "offset": roff, "size": size})
        tables.append({"type": ext.decode("ascii", "replace"), "count": count,
                       "offset": offset, "entries": entries})
    return data, {
        "copyright": copyright_.split(b"\0")[0].decode("ascii", "replace"),
        "version": version.decode("ascii", "replace"),
        "archive_type": archive_type.split(b"\0")[0].decode("ascii", "replace"),
        "table_count": table_count, "first_file_offset": first_file, "tables": tables,
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    sub = ap.add_subparsers(dest="cmd", required=True)
    lp = sub.add_parser("list")
    lp.add_argument("archive")
    ep = sub.add_parser("extract")
    ep.add_argument("archive")
    ep.add_argument("output_dir")
    ep.add_argument("--type", dest="types", action="append")
    ep.add_argument("--id", dest="ids", type=int, action="append")
    args = ap.parse_args()
    data, meta = parse(args.archive)
    if args.cmd == "list":
        print(json.dumps({k: v for k, v in meta.items() if k != "tables"}, indent=2))
        for table in meta["tables"]:
            print(f"\n{table['type']!r}: {table['count']} resources")
            for entry in table["entries"][:12]:
                print(f"  {entry['id']:>7}  {entry['size']:>9} bytes")
            if table["count"] > 12:
                print(f"  ... {table['count'] - 12} more")
        return
    out = Path(args.output_dir)
    out.mkdir(parents=True, exist_ok=True)
    written = 0
    for table in meta["tables"]:
        if args.types and table["type"] not in args.types:
            continue
        ext = table["type"].strip() or "bin"
        for entry in table["entries"]:
            if args.ids and entry["id"] not in args.ids:
                continue
            target = out / f"{entry['id']}.{ext}"
            target.write_bytes(data[entry["offset"]:entry["offset"] + entry["size"]])
            written += 1
    print(f"Extracted {written} resource(s) to {out}")


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        sys.exit(2)
