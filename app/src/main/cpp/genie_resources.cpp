#include "genie_resources.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <limits>

namespace aoe::genie {
namespace {

bool rangeOk(std::size_t size, std::uint64_t offset, std::uint64_t length) {
    return offset <= size && length <= static_cast<std::uint64_t>(size) - offset;
}

std::uint16_t u16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0]) |
           (static_cast<std::uint16_t>(p[1]) << 8);
}
std::uint32_t u32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) |
           (static_cast<std::uint32_t>(p[3]) << 24);
}
std::int32_t i32(const std::uint8_t* p) {
    return static_cast<std::int32_t>(u32(p));
}
bool fail(std::string* error, const char* message) {
    if (error) *error = message;
    return false;
}

std::string trim(std::string value) {
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front())))
        value.erase(value.begin());
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back())))
        value.pop_back();
    return value;
}

bool nextLine(const std::string& text, std::size_t& pos, std::string& line) {
    if (pos > text.size()) return false;
    const auto end = text.find('\n', pos);
    if (end == std::string::npos) {
        line = text.substr(pos);
        pos = text.size() + 1;
    } else {
        line = text.substr(pos, end - pos);
        pos = end + 1;
    }
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return true;
}

bool parseUnsigned(const std::string& line, int& value, int maximum = 255) {
    const std::string s = trim(line);
    if (s.empty()) return false;
    try {
        std::size_t used = 0;
        const int parsed = std::stoi(s, &used, 10);
        if (used != s.size() || parsed < 0 || parsed > maximum) return false;
        value = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace

bool findDrsResource(ByteView archive, const char* extension, std::uint32_t id,
                     ByteView& resource, std::string* error) {
    resource = {};
    if (!archive.data || archive.size < 64) return fail(error, "DRS header is truncated");
    const std::uint32_t tableCount = u32(archive.data + 56);
    if (tableCount > 4096) return fail(error, "DRS table count is unreasonable");
    const std::string wanted = trim(extension ? extension : "");
    std::uint64_t tablePos = 64;
    for (std::uint32_t t = 0; t < tableCount; ++t) {
        if (!rangeOk(archive.size, tablePos, 12))
            return fail(error, "DRS table header is outside the archive");
        std::string ext(reinterpret_cast<const char*>(archive.data + tablePos), 4);
        ext = trim(ext);
        const std::uint32_t entriesOffset = u32(archive.data + tablePos + 4);
        const std::uint32_t count = u32(archive.data + tablePos + 8);
        tablePos += 12;
        const std::uint64_t tableBytes = static_cast<std::uint64_t>(count) * 12;
        if (count > 10000000 || !rangeOk(archive.size, entriesOffset, tableBytes))
            return fail(error, "DRS resource table has invalid bounds");
        // Classic DRS stores four-character extensions in reverse byte order.
        // Accept the raw spelling as well for existing callers.
        std::string canonical = ext;
        std::reverse(canonical.begin(), canonical.end());
        if (ext != wanted && canonical != wanted) continue;
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint8_t* entry = archive.data + entriesOffset + i * 12;
            const std::uint32_t resourceId = u32(entry);
            const std::uint32_t offset = u32(entry + 4);
            const std::uint32_t size = u32(entry + 8);
            if (!rangeOk(archive.size, offset, size))
                return fail(error, "DRS resource exceeds archive bounds");
            if (resourceId == id) {
                resource = {archive.data + offset, size};
                return true;
            }
        }
    }
    return fail(error, "Requested DRS resource was not found");
}

bool parseJascPalette(ByteView bytes, std::array<Rgba, 256>& palette,
                      std::size_t& colorCount, std::string* error) {
    colorCount = 0;
    if (!bytes.data || bytes.size == 0) return fail(error, "Palette is empty");
    const std::string text(reinterpret_cast<const char*>(bytes.data), bytes.size);
    std::size_t pos = 0;
    std::string line;
    int count = 0;
    if (!nextLine(text, pos, line) || trim(line) != "JASC-PAL")
        return fail(error, "Palette is not JASC-PAL");
    if (!nextLine(text, pos, line) || trim(line) != "0100")
        return fail(error, "Unsupported JASC-PAL version");
    if (!nextLine(text, pos, line) || !parseUnsigned(line, count, 256) || count < 1 || count > 256)
        return fail(error, "Invalid JASC-PAL color count");
    for (int i = 0; i < count; ++i) {
        if (!nextLine(text, pos, line)) return fail(error, "Palette has too few colors");
        int r = 0, g = 0, b = 0;
        const std::string s = trim(line);
        const auto first = s.find_first_of(" \t");
        if (first == std::string::npos) return fail(error, "Invalid palette RGB row");
        const auto secondStart = s.find_first_not_of(" \t", first);
        if (secondStart == std::string::npos) return fail(error, "Invalid palette RGB row");
        const auto secondEnd = s.find_first_of(" \t", secondStart);
        if (secondEnd == std::string::npos) return fail(error, "Invalid palette RGB row");
        const auto thirdStart = s.find_first_not_of(" \t", secondEnd);
        if (thirdStart == std::string::npos) return fail(error, "Invalid palette RGB row");
        if (!parseUnsigned(s.substr(0, first), r) ||
            !parseUnsigned(s.substr(secondStart, secondEnd - secondStart), g) ||
            !parseUnsigned(s.substr(thirdStart), b))
            return fail(error, "Invalid palette RGB values");
        palette[static_cast<std::size_t>(i)] =
            {static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g),
             static_cast<std::uint8_t>(b), 255};
    }
    colorCount = static_cast<std::size_t>(count);
    return true;
}

bool decodeSlpFrame(ByteView slp, std::uint32_t frameIndex, std::uint8_t playerColor,
                    const std::array<Rgba, 256>& palette, std::size_t paletteSize,
                    SlpFrame& output, std::string* error) {
    output = {};
    if (!slp.data || slp.size < 32) return fail(error, "SLP header is truncated");
    if (std::memcmp(slp.data, "2.0N", 4) != 0)
        return fail(error, "Unsupported SLP version; expected 2.0N");
    const std::uint32_t frameCount = u32(slp.data + 4);
    if (frameCount == 0 || frameCount > 10000 ||
        !rangeOk(slp.size, 32, static_cast<std::uint64_t>(frameCount) * 32))
        return fail(error, "Invalid SLP frame count");
    if (frameIndex >= frameCount) return fail(error, "SLP frame index is out of range");
    if (playerColor < 1 || playerColor > 8) return fail(error, "Player color must be 1..8");
    if (paletteSize == 0 || paletteSize > palette.size())
        return fail(error, "Palette size is invalid");

    const std::uint8_t* frame = slp.data + 32 + static_cast<std::size_t>(frameIndex) * 32;
    const std::uint32_t commandTable = u32(frame);
    const std::uint32_t edgeTable = u32(frame + 4);
    const std::uint32_t width = u32(frame + 16);
    const std::uint32_t height = u32(frame + 20);
    const std::int32_t hotspotX = i32(frame + 24);
    const std::int32_t hotspotY = i32(frame + 28);
    if (width == 0 || height == 0 || width > 8192 || height > 8192 ||
        static_cast<std::uint64_t>(width) * height > 64000000)
        return fail(error, "SLP frame dimensions are invalid");
    const std::uint64_t tableBytes = static_cast<std::uint64_t>(height) * 4;
    if (!rangeOk(slp.size, commandTable, tableBytes) ||
        !rangeOk(slp.size, edgeTable, tableBytes))
        return fail(error, "SLP row tables exceed resource bounds");

    output.width = width;
    output.height = height;
    output.hotspotX = hotspotX;
    output.hotspotY = hotspotY;
    output.rgba.assign(static_cast<std::size_t>(width) * height * 4, 0);

    for (std::uint32_t y = 0; y < height; ++y) {
        const std::uint8_t* edge = slp.data + edgeTable + static_cast<std::size_t>(y) * 4;
        const std::uint16_t left = u16(edge);
        const std::uint16_t right = u16(edge + 2);
        if (left == 0x8000 || right == 0x8000) continue;
        if (static_cast<std::uint32_t>(left) + right > width)
            return fail(error, "SLP edge row exceeds frame width");
        const std::uint32_t rowEnd = width - right;
        std::uint32_t x = left;
        std::size_t pos = u32(slp.data + commandTable + static_cast<std::size_t>(y) * 4);
        if (pos >= slp.size) return fail(error, "SLP command offset is outside resource");
        bool ended = false;
        std::uint32_t steps = 0;
        auto put = [&](std::uint16_t index) {
            if (index >= paletteSize) return false;
            if (x < rowEnd) {
                const std::size_t at = (static_cast<std::size_t>(y) * width + x) * 4;
                output.rgba[at] = palette[index].r;
                output.rgba[at + 1] = palette[index].g;
                output.rgba[at + 2] = palette[index].b;
                output.rgba[at + 3] = 255;
            }
            ++x;
            return true;
        };
        auto take = [&](std::size_t n) { return rangeOk(slp.size, pos, n); };

        while (!ended) {
            if (++steps > width * 4 + 1024 || pos >= slp.size)
                return fail(error, "Malformed SLP command stream");
            const std::uint8_t cmd = slp.data[pos++];
            const std::uint8_t kind = cmd & 0x0F;
            std::uint32_t count = 0;
            if (kind == 0x0F) {
                ended = true;
            } else if (kind == 0x00 || kind == 0x04 || kind == 0x08 || kind == 0x0C) {
                count = cmd >> 2;
                if (count == 0 || !take(count)) return fail(error, "Invalid lesser draw command");
                for (std::uint32_t i = 0; i < count; ++i)
                    if (!put(slp.data[pos++])) return fail(error, "SLP palette index out of range");
            } else if (kind == 0x01 || kind == 0x05 || kind == 0x09 || kind == 0x0D) {
                count = cmd >> 2;
                if (count == 0) {
                    if (!take(1)) return fail(error, "Truncated lesser skip command");
                    count = slp.data[pos++];
                }
                x += count;
            } else if (kind == 0x02) {
                if (!take(1)) return fail(error, "Truncated greater draw command");
                count = (static_cast<std::uint32_t>(cmd & 0xF0) << 4) + slp.data[pos++];
                if (count == 0 || !take(count)) return fail(error, "Invalid greater draw command");
                for (std::uint32_t i = 0; i < count; ++i)
                    if (!put(slp.data[pos++])) return fail(error, "SLP palette index out of range");
            } else if (kind == 0x03) {
                if (!take(1)) return fail(error, "Truncated greater skip command");
                x += (static_cast<std::uint32_t>(cmd & 0xF0) << 4) + slp.data[pos++];
            } else if (kind == 0x06 || kind == 0x07 || kind == 0x0A || kind == 0x0B) {
                count = cmd >> 4;
                if (count == 0) {
                    if (!take(1)) return fail(error, "Truncated SLP run length");
                    count = slp.data[pos++];
                }
                if (kind == 0x06) {
                    if (!take(count)) return fail(error, "Truncated player-color draw");
                    for (std::uint32_t i = 0; i < count; ++i) {
                        const std::uint16_t index = static_cast<std::uint16_t>(slp.data[pos++]) +
                                                    static_cast<std::uint16_t>(playerColor) * 16;
                        if (!put(index)) return fail(error, "SLP player palette index out of range");
                    }
                } else if (kind == 0x07 || kind == 0x0A) {
                    if (!take(1)) return fail(error, "Truncated SLP fill command");
                    std::uint16_t index = slp.data[pos++];
                    if (kind == 0x0A) index += static_cast<std::uint16_t>(playerColor) * 16;
                    for (std::uint32_t i = 0; i < count; ++i)
                        if (!put(index)) return fail(error, "SLP fill palette index out of range");
                } else {
                    x += count; // Shadow-only pixels are not drawn in this first renderer.
                }
            } else if (kind == 0x0E) {
                if (cmd == 0x0E || cmd == 0x1E || cmd == 0x2E || cmd == 0x3E) {
                    // Reserved no-op commands.
                } else if (cmd == 0x4E || cmd == 0x6E) {
                    ++x;
                } else if (cmd == 0x5E || cmd == 0x7E || cmd == 0x9E) {
                    if (!take(1)) return fail(error, "Truncated extended SLP command");
                    count = slp.data[pos++];
                    if (cmd == 0x9E) {
                        if (!take(static_cast<std::size_t>(count) * 4))
                            return fail(error, "Truncated alpha command payload");
                        pos += static_cast<std::size_t>(count) * 4;
                    } else {
                        x += count;
                    }
                } else {
                    return fail(error, "Unsupported extended SLP command");
                }
            } else {
                return fail(error, "Unsupported SLP drawing command");
            }
            if (x > rowEnd) return fail(error, "SLP drawing command exceeds row outline");
        }
        if (x != rowEnd) return fail(error, "SLP row ended before its outline");
    }
    return true;
}

} // namespace aoe::genie
