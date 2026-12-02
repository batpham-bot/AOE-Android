"""Read original classic scenario containers, without distributing game data."""
import argparse
import json
import struct
import zlib
import zipfile
import hashlib
import math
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
                candidates.append((width, height, payload[pos+12:end], end))
        pos = payload.find(marker, pos + 4)
    if len(candidates) != 1:
        raise ValueError("Unsupported or ambiguous map layout")
    return candidates[0]

def read_objects(payload, offset):
    # Classic 1.11: nine owner groups, eight four-float resource records,
    # 23-byte object records (no garrison field in this edition).
    if offset + 132 > len(payload):
        raise ValueError("Truncated resources")
    groups, = struct.unpack_from("<I", payload, offset)
    if groups != 9:
        raise ValueError("Unsupported owner count")
    pos = offset + 132
    objects = []
    for owner in range(groups):
        if pos + 4 > len(payload):
            raise ValueError("Truncated owner group")
        count, = struct.unpack_from("<I", payload, pos)
        pos += 4
        if count > 100000 or pos + count * 23 > len(payload):
            raise ValueError("Invalid object count")
        for x, y, z, spawn, kind, state, rotation in struct.iter_unpack(
                "<fffIhBf", payload[pos:pos + count * 23]):
            if not all(math.isfinite(v) for v in (x, y, z, rotation)):
                raise ValueError("Invalid object coordinates")
            objects.append(dict(owner=owner, x=x, y=y, z=z, spawn_id=spawn,
                                object_id=kind, state=state, rotation=rotation, frame=0))
        pos += count * 23
    if pos + 4 > len(payload) or struct.unpack_from("<I", payload, pos)[0] != groups:
        raise ValueError("Unexpected player section")
    return objects

def describe(name, raw):
    payload = read_scenario(raw)
    width, height, tiles, offset = map_tiles(payload)
    objects = read_objects(payload, offset)
    return dict(object_count=len(objects), owner_counts=[sum(o['owner']==i for o in objects) for i in range(9)], width=width, height=height, terrain_ids=sorted(set(tiles[::3])), elevation_levels=sorted(set(tiles[1::3])), name=name, sha256=hashlib.sha256(raw).hexdigest(), version="1.11", decoded_bytes=len(payload),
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

def export_map(path, destination):
    with path.open("rb") as stream:
        payload = read_scenario(stream.read(LIMIT + 1))
    width, height, tiles, offset = map_tiles(payload)
    objects = read_objects(payload, offset)
    resources = [struct.unpack_from("<ffff", payload, offset + 4 + i*16)
                 for i in range(8)]
    result = dict(format="aoe-classic-map-v1", width=width, height=height,
                  terrain=list(tiles[::3]), elevation=list(tiles[1::3]),
                  tile_flags=list(tiles[2::3]), objects=objects,
                  resources=resources)
    with destination.open("x", encoding="utf-8") as stream:
        json.dump(result, stream, ensure_ascii=False, allow_nan=False,
                  separators=(",", ":"))

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scenario", type=Path)
    parser.add_argument("--export", type=Path, help="Export one private scenario to JSON")
    args = parser.parse_args()
    if args.export:
        export_map(args.scenario, args.export)
    else:
        print(json.dumps(inspect(args.scenario), ensure_ascii=False, indent=2))
