# AOE1 resource inspection

Keep legally obtained game archives on your own device. Do not commit proprietary game archives or extracted assets to this public repository.

## DRS inventory and extraction

```bash
python3 tools/aoe_drs_tool.py list /path/to/graphics.drs
python3 tools/aoe_drs_tool.py list /path/to/Interfac.drs
python3 tools/aoe_drs_tool.py extract /path/to/Interfac.drs ./out --id 50500
python3 tools/aoe_drs_tool.py extract /path/to/graphics.drs ./out --type 'slp '
```

## Classic SLP 2.0N preview

Install Pillow, then render a sprite directly from the two DRS archives:

```bash
python3 -m pip install pillow
python3 tools/aoe_slp_tool.py /path/to/graphics.drs 177 --interface-drs /path/to/Interfac.drs --player 3 --frame 0 --out wonder.png
```

The tool reads SLP 2.0N frames, row edge tables and drawing commands, applies the JASC-PAL palette resource (default ID 50500), and writes a transparent PNG. Select a different frame with `--frame` and player color 1-8 with `--player`.

This decoder is a development/inspection utility. It deliberately targets classic SLP 2.0N assets; it is not yet integrated into the Android renderer. Shadow pixels are omitted in the preview, and animation timing, terrain blending, sprite layering and all game logic are outside its scope.

## Validation against the supplied archive

The user's supplied archive was inspected locally and is not stored in this repository. The decoder was tested against the base `data/graphics.drs` and palette resource `50500` from `data/Interfac.drs`: all 683 SLP resources and all 12,675 frames decoded without parser errors. This validates file parsing, not visual fidelity for every sprite or in-game rendering.

## Next milestones

1. Integrate palette and SLP frame rendering into the Android/SDL renderer.
2. Parse `Empires.dat` and scenario/campaign metadata.
3. Replace the current tile-map prototype with a real map, units, animation, pathfinding, UI and simulation.
