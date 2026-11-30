# AOE1 resource pipeline

Keep legally obtained game archives on your own device. Do not commit proprietary game archives or extracted assets to this public repository.

## Developer inspection tools

    python3 tools/aoe_drs_tool.py list /path/to/graphics.drs
    python3 tools/aoe_slp_tool.py /path/to/graphics.drs 177 --interface-drs /path/to/Interfac.drs --player 3 --frame 0 --out wonder.png

The Python tool previews classic SLP 2.0N frames as transparent PNG files.

## Native Android resource module

The app/src/main/cpp/genie_resources.h and genie_resources.cpp files provide:

- DRS resource lookup by four-character extension and resource ID, with bounds checks.
- JASC-PAL palette parsing (up to 256 colors).
- Classic Genie SLP 2.0N frame decoding to RGBA pixels.
- Player color remapping for player colors 1 through 8.
- Hotspot and frame dimension output.

The module is compiled into the Android native library. It is not yet connected to Android file selection or the SDL scene renderer. Shadow-only SLP pixels are transparent in this initial decoder.

The expected palette resource is ID 50500 in the anib table of the user's Interfac.drs; sprite frames are normally stored in pls tables in graphics DRS archives.

## Next steps

1. Add a Storage Access Framework picker and copy user-selected DRS archives into app-private storage.
2. Open the selected archives through the native DRS reader.
3. Decode a known sprite and draw it in SDL, including hotspot offsets and transparency.
4. Add animation timing, shadows, terrain blending, and game-data parsing.
