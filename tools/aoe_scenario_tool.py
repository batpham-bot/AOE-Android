"""Read original classic scenario containers, without distributing game data."""
import argparse
import json
import struct
import zlib
import zipfile
import hashlib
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
    try:
        payload = decoder.decompress(raw[offset:], LIMIT + 1)
    except zlib.error as exc:
        raise ValueError("Invalid scenario compression") from exc
    if len(payload) > LIMIT or not decoder.eof or decoder.unused_data:
        raise ValueError("Invalid scenario payload")
    if len(payload) < 8:
        raise ValueError("Truncated scenario")
    return payload

def map_tiles(payload):
    """Locate classic 1.15 map section using the four section separators.
    Reject unfamiliar layouts rather than guessing terrain offsets.
    """
    marker = b"\x9d\xff\xff\xff"
    candidates = []
    pos = payload.find(marker)
    while pos >= 0:
        if (pos >= 1424 and payload[pos-1424:pos-1420] == marker
                and pos >= 14012 and payload[pos-14012:pos-14008] == marker
                and pos >= 14272 and payload[pos-14272:pos-14268] == marker
                and pos + 12 <= len(payload)):
            width, height = struct.unpack_from("<II", payload, pos + 4)
            end = pos + 12 + 3 * width * height
            if 1 <= width <= 512 and 1 <= height <= 512 and end + 4 <= len(payload):
                candidates.append((width, height, payload[pos+12:end]))
        pos = payload.find(marker, pos + 4)
    if len(candidates) != 1:
        raise ValueError("Unsupported or ambiguous map layout")
    return candidates[0]

def describe(name, raw):
    payload = read_scenario(raw)
    width, height, tiles = map_tiles(payload)
    return dict(width=width, height=height, terrain_ids=sorted(set(tiles[::3])), elevation_levels=sorted(set(tiles[1::3])), name=name, sha256=hashlib.sha256(raw).hexdigest(), version="1.11", decoded_bytes=len(payload),
                next_object_id=struct.unpack_from("<I", payload)[0],
                data_version=struct.unpack_from("<f", payload, 4)[0])

def inspect(path):
    if path.suffix.lower() == ".zip":
        results = []
        with zipfile.ZipFile(path) as archive:
            for entry in archive.infolist():
                if Path(entry.filename).suffix.lower() not in (".scn", ".scx"):
                    continue
                try:
                    if entry.file_size > LIMIT:
                        raise ValueError("Scenario too large")
                    with archive.open(entry) as stream:
                        results.append(describe(entry.filename, stream.read(LIMIT + 1)))
                except (ValueError, OSError, zipfile.BadZipFile) as exc:
                    results.append(dict(name=entry.filename, error=str(exc)))
        return results
    with path.open("rb") as stream:
        return describe(path.name, stream.read(LIMIT + 1))

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scenario", type=Path)
    args = parser.parse_args()
    print(json.dumps(inspect(args.scenario), ensure_ascii=False, indent=2))
