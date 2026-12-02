"""Cross-reference private map exports and DAT catalogs without guessing civilization."""
import argparse
import csv
import json
from pathlib import Path

def link(scenario, units, graphics, owner_civs):
    catalog = {}
    for row in units:
        key = (int(row["civ_index"]), int(row["unit_index"]))
        if key in catalog:
            raise ValueError("Duplicate unit slot")
        catalog[key] = row
    sprites = {int(g["index"]): int(g["slp"]) for g in graphics}
    result = []
    for obj in scenario["objects"]:
        owner = int(obj["owner"])
        civ = owner_civs.get(str(owner))
        unit = catalog.get((int(civ), int(obj["object_id"]))) if civ is not None else None
        graphic = int(unit["standing_graphic"]) if unit else None
        slp = sprites.get(graphic)
        status = ("owner_unmapped" if civ is None else "unit_missing" if unit is None
                  else "graphic_missing" if slp is None or slp < 0 else "linked")
        result.append(dict(object=obj, civilization=civ, unit=unit, slp=slp, status=status))
    return result

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("scenario", "units", "graphics", "owner_civs", "output"):
        p.add_argument(name, type=Path)
    a = p.parse_args()
    with a.units.open(newline="", encoding="utf-8") as stream:
        rows = list(csv.DictReader(stream))
    result = link(json.loads(a.scenario.read_text()), rows,
                  json.loads(a.graphics.read_text()), json.loads(a.owner_civs.read_text()))
    with a.output.open("x", encoding="utf-8") as stream:
        json.dump(result, stream, allow_nan=False)
