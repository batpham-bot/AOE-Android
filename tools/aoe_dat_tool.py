"""Inspect privately supplied classic AOE DAT files; no proprietary assets included."""
import argparse
import json
import pathlib
import zlib
import struct

MAX_SIZE = 32 * 1024 * 1024

def read_dat(path):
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
    return raw, data

def inspect_dat(path):
    raw, data = read_dat(path)
    # Preserve unknown header fields without assigning unverified semantics.
    return {"version": data[:7].decode("ascii"),
            "compressed_bytes": len(raw), "decoded_bytes": len(data),
            "header_u16": list(struct.unpack_from("<HH", data, 8)),
            "header_hex": data[:64].hex()}

def graphics_catalog(data):
    """Read classic VER 3.7 graphic records, not unit definitions.
    Layout reference: https://github.com/Tapsa/genieutils (LGPL-3.0-or-later).
    Layout requires validation against actual base and expansion DAT files.
    """
    def take(n):
        nonlocal p
        if n < 0 or p+n > len(data):
            raise ValueError("Truncated DAT")
        start=p
        p+=n
        return start
    def count(limit):
        n=struct.unpack_from("<H",data,take(2))[0]
        if n>limit: raise ValueError("Invalid count")
        return n
    p=8
    restrictions=count(1024)
    terrains=count(1024)
    take(4*restrictions*(1+terrains))
    take(count(1024)*36)
    sounds=count(4096)
    for _ in range(sounds):
        take(4)
        items=count(4096)
        take(4+19*items)
    graphics=count(16384)
    pointers=struct.unpack_from("<"+"I"*graphics,data,take(4*graphics))
    result=[]
    for index, pointer in enumerate(pointers):
        if not pointer: continue
        start=take(77)
        name=data[start:start+21].split(b"\0")[0].decode("ascii",errors="replace")
        slp=struct.unpack_from("<i",data,start+34)[0]
        deltas=struct.unpack_from("<H",data,start+52)[0]
        frames,angles=struct.unpack_from("<HH",data,start+57)
        duration=struct.unpack_from("<f",data,start+65)[0]
        if deltas>4096 or angles>360: raise ValueError("Invalid graphic record")
        take(16*deltas+(12*angles if data[start+56] else 0))
        result.append(dict(index=index,name=name,slp=slp,frames=frames,angles=angles,frame_seconds=duration))
    return result

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dat", type=pathlib.Path)
    parser.add_argument("--graphics", action="store_true")
    args = parser.parse_args()
    print(json.dumps(graphics_catalog(read_dat(args.dat)[1]) if args.graphics else inspect_dat(args.dat), indent=2))
