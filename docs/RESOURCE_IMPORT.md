# AOE1 resource pipeline

## Device import

The Android app uses the Storage Access Framework folder picker. It copies supported DRS archives, DAT data, campaign/scenario and AI files to app-private storage. No broad storage permission is requested and imported data is not uploaded.

## Native resource module

- DRS lookup by four-character extension and resource ID with bounds checks.
- JASC-PAL parsing (up to 256 colors).
- Classic Genie SLP 2.0N frame decoding to RGBA.
- Player color remapping for player colors 1 through 8.
- Frame hotspot and dimensions.

After import, the app locates the base Interfac.drs and graphics.drs, reads palette resource 50500 from the anib table, and attempts to decode resource 177 from the pls table as a first rendering proof.

## Current limitations

The first renderer omits shadow pixels and does not yet implement terrain composition, animated frame timing, unit/building selection or gameplay. Resource IDs and palette variants can differ between game editions; the sample sprite is diagnostic, not a final game asset selection.

## Developer tools

    python3 tools/aoe_drs_tool.py list /path/to/graphics.drs
    python3 tools/aoe_slp_tool.py /path/to/graphics.drs 177 --interface-drs /path/to/Interfac.drs --player 1 --frame 0 --out sprite.png
