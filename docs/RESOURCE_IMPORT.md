# AOE1 resource inspection

The repository does not store proprietary game archives. Keep your legally obtained game files on your own device and use the local inspection tool below.

## DRS inspector (first milestone)

```bash
python3 tools/aoe_drs_tool.py list /path/to/graphics.drs
python3 tools/aoe_drs_tool.py list /path/to/Interfac.drs
python3 tools/aoe_drs_tool.py extract /path/to/Interfac.drs ./out --id 50500
python3 tools/aoe_drs_tool.py extract /path/to/graphics.drs ./out --type 'slp '
```

The tool reads the 64-byte Genie DRS header, table directory and 12-byte resource records. It validates all offsets and sizes before reading. Resource names are numeric IDs; the extension comes from the DRS table (for example, `slp `, `wav `, or `bina`).

## Verified against the supplied archive structure

The supplied ZIP was inspected locally; its contents are not committed to this repository. It contains:
- `data/graphics.drs`, `data/Interfac.drs`, `data/sounds.drs`, `data/Terrain.drs`, `data/Border.drs`
- `data/Empires.dat` and `data2/empires.dat`
- a second set of graphics/interface/sound archives in `data2/`
- `Empires.exe` and `Empiresx.exe` (Windows executables, not Android-native engines)

## Scope and limitations

This milestone only inventories and extracts DRS resources. It does not yet decode SLP animation frames, apply palettes, parse Empires.dat, or implement gameplay. Extracted resources remain local and should not be uploaded to the public repository. The next milestone is SLP + palette decoding, then DAT schema analysis.
