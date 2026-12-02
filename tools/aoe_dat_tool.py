"""Inspect privately supplied classic AOE DAT files; no proprietary assets included."""
import argparse
import json
import pathlib
import zlib
import struct

MAX_SIZE = 32 * 1024 * 1024

def inspect_dat(path):
    with open(path, "rb") as stream:
        raw = stream.read(MAX_SIZE + 1)
    if len(raw) > MAX_SIZE:
        raise ValueError("Compressed input exceeds limit")
    decoder = zlib.decompressobj(-15)
    data = decoder.decompress(raw, MAX_SIZE + 1)
    if len(data) > MAX_SIZE or not decoder.eof or decoder.unused_data:
        raise ValueError("Invalid or oversized raw DEFLATE stream")
    if len(data) < 12 or data[:8] != b"VER 3.7\x00":
        raise ValueError("Unsupported DAT version")
    # Preserve unknown header fields without assigning unverified semantics.
    return {"version": data[:7].decode("ascii"),
            "compressed_bytes": len(raw), "decoded_bytes": len(data),
            "header_u16": list(struct.unpack_from("<HH", data, 8)),
            "header_hex": data[:64].hex()}

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dat", type=pathlib.Path)
    args = parser.parse_args()
    print(json.dumps(inspect_dat(args.dat), indent=2))
