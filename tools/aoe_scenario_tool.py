"""Read original classic scenario containers, without distributing game data."""
import argparse
import json
import struct
import zlib
from pathlib import Path

LIMIT = 32 * 1024 * 1024

def read_scenario(raw):
    if len(raw) < 28 or raw[:4] != b"1.11":
        raise ValueError("Unsupported scenario header")
    header_length, = struct.unpack_from("<I", raw, 4)
    offset = 8 + header_length
    if not 28 <= offset < len(raw) or len(raw) > LIMIT:
        raise ValueError("Invalid scenario length")
    decoder = zlib.decompressobj(-15)
    payload = decoder.decompress(raw[offset:], LIMIT + 1)
    if len(payload) > LIMIT or not decoder.eof or decoder.unused_data:
        raise ValueError("Invalid scenario payload")
    if len(payload) < 8:
        raise ValueError("Truncated scenario")
    return payload

def inspect(path):
    with path.open("rb") as stream:
        raw = stream.read(LIMIT + 1)
    payload = read_scenario(raw)
    return dict(name=path.name, version="1.11", decoded_bytes=len(payload),
                next_object_id=struct.unpack_from("<I", payload)[0],
                data_version=struct.unpack_from("<f", payload, 4)[0])

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scenario", type=Path)
    args = parser.parse_args()
    print(json.dumps(inspect(args.scenario), ensure_ascii=False, indent=2))
