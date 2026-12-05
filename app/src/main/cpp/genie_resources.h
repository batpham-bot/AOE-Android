#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace aoe::genie {

struct ByteView {
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;
};

struct Rgba {
    std::uint8_t r = 0, g = 0, b = 0, a = 255;
};

struct SlpFrame {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::int32_t hotspotX = 0;
    std::int32_t hotspotY = 0;
    std::vector<std::uint8_t> rgba;
};

// DRS extensions are compared after trimming leading/trailing ASCII spaces.
bool findDrsResource(ByteView archive, const char* extension, std::uint32_t id,
                     ByteView& resource, std::string* error = nullptr);

// Reads a classic JASC-PAL palette. At most 256 colors are accepted.
bool parseJascPalette(ByteView bytes, std::array<Rgba, 256>& palette,
                      std::size_t& colorCount, std::string* error = nullptr);

// Decodes one classic Genie SLP 2.0N frame into straight-alpha RGBA.
// Player color is 1..8. Shadow-only pixels are intentionally transparent.
bool decodeSlpFrame(ByteView slp, std::uint32_t frameIndex, std::uint8_t playerColor,
                    const std::array<Rgba, 256>& palette, std::size_t paletteSize,
                    SlpFrame& output, std::string* error = nullptr);

} // namespace aoe::genie
