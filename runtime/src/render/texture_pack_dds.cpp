// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
// DDS layout parsing for texture_pack.h (linked with galaxy_picture_codecs and galaxy_render).

#include "galaxy/render/texture_pack.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace galaxy::render {
namespace {

std::uint32_t read32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1]) << 8u |
           static_cast<std::uint32_t>(p[2]) << 16u | static_cast<std::uint32_t>(p[3]) << 24u;
}

constexpr std::uint32_t fourcc(char a, char b, char c, char d) noexcept {
    return static_cast<std::uint32_t>(static_cast<std::uint8_t>(a)) |
           (static_cast<std::uint32_t>(static_cast<std::uint8_t>(b)) << 8u) |
           (static_cast<std::uint32_t>(static_cast<std::uint8_t>(c)) << 16u) |
           (static_cast<std::uint32_t>(static_cast<std::uint8_t>(d)) << 24u);
}

DdsFormat dds_dxgi(std::uint32_t dxgi) noexcept {
    switch (dxgi) {
    case 70:
    case 71:
    case 72: return DdsFormat::BC1;
    case 73:
    case 74:
    case 75: return DdsFormat::BC2;
    case 76:
    case 77:
    case 78: return DdsFormat::BC3;
    case 79:
    case 80: return DdsFormat::BC4;
    case 82:
    case 83: return DdsFormat::BC5;
    case 97:
    case 98:
    case 99: return DdsFormat::BC7;
    case 27:
    case 28:
    case 29: return DdsFormat::RGBA8;
    case 87:
    case 90:
    case 91: return DdsFormat::BGRA8;
    default: return DdsFormat::Unknown;
    }
}

std::uint32_t dds_block_bytes(DdsFormat format) noexcept {
    switch (format) {
    case DdsFormat::BC1:
    case DdsFormat::BC4: return 8u;
    case DdsFormat::BC2:
    case DdsFormat::BC3:
    case DdsFormat::BC5:
    case DdsFormat::BC7: return 16u;
    default: return 0u;
    }
}

}  // namespace

bool parse_dds(const std::span<const std::uint8_t> file, DdsLayout& out) noexcept {
    if (file.size() < 128u || read32(file.data()) != fourcc('D', 'D', 'S', ' ') || read32(file.data() + 4u) != 124u) {
        return false;
    }
    const std::uint8_t* h = file.data() + 4u;
    const std::uint32_t height = read32(h + 8u);
    const std::uint32_t width = read32(h + 12u);
    const std::uint32_t depth = read32(h + 20u);
    std::uint32_t levels = read32(h + 24u);
    const std::uint8_t* pf = h + 72u;
    const std::uint32_t pf_flags = read32(pf + 4u);
    const std::uint32_t code = read32(pf + 8u);
    const std::uint32_t bits = read32(pf + 12u);
    const std::uint32_t r_mask = read32(pf + 16u);
    const std::uint32_t a_mask = read32(pf + 28u);
    constexpr std::uint32_t kFourCC = 0x4u;
    constexpr std::uint32_t kRgb = 0x40u;
    std::size_t offset = 128u;
    DdsFormat format = DdsFormat::Unknown;
    if ((pf_flags & kFourCC) != 0u) {
        if (code == fourcc('D', 'X', '1', '0')) {
            if (file.size() < 148u || read32(file.data() + 132u) != 3u || read32(file.data() + 140u) > 1u) return false;
            format = dds_dxgi(read32(file.data() + 128u));
            offset = 148u;
        } else if (code == fourcc('D', 'X', 'T', '1')) {
            format = DdsFormat::BC1;
        } else if (code == fourcc('D', 'X', 'T', '2') || code == fourcc('D', 'X', 'T', '3')) {
            format = DdsFormat::BC2;
        } else if (code == fourcc('D', 'X', 'T', '4') || code == fourcc('D', 'X', 'T', '5')) {
            format = DdsFormat::BC3;
        } else if (code == fourcc('A', 'T', 'I', '1') || code == fourcc('B', 'C', '4', 'U')) {
            format = DdsFormat::BC4;
        } else if (code == fourcc('A', 'T', 'I', '2') || code == fourcc('B', 'C', '5', 'U')) {
            format = DdsFormat::BC5;
        }
    } else if ((pf_flags & kRgb) != 0u && bits == 32u && a_mask == 0xFF000000u) {
        format = r_mask == 0x00FF0000u ? DdsFormat::BGRA8 : r_mask == 0x000000FFu ? DdsFormat::RGBA8 : DdsFormat::Unknown;
    }
    const std::uint32_t block = dds_block_bytes(format);
    if (format == DdsFormat::Unknown || width == 0u || height == 0u || width > 16384u || height > 16384u || depth > 1u) {
        return false;
    }
    levels = std::clamp<std::uint32_t>(levels, 1u, NEBULA_TEXTURE_MAX_LEVELS);
    levels = std::min(levels, static_cast<std::uint32_t>(std::bit_width(std::max(width, height))));
    out = DdsLayout{};
    out.format = format;
    out.width = width;
    out.height = height;
    std::size_t at = offset;
    std::uint32_t kept = 0;
    for (std::uint32_t level = 0; level < levels; ++level) {
        const std::uint32_t lw = std::max(1u, width >> level);
        const std::uint32_t lh = std::max(1u, height >> level);
        const std::uint32_t row_bytes = block != 0u ? ((lw + 3u) / 4u) * block : lw * 4u;
        const std::uint32_t rows = block != 0u ? (lh + 3u) / 4u : lh;
        const std::size_t bytes = static_cast<std::size_t>(row_bytes) * rows;
        if (at + bytes > file.size()) break;
        out.level_offset[level] = at;
        out.row_bytes[level] = row_bytes;
        out.rows[level] = rows;
        at += bytes;
        ++kept;
    }
    out.levels = kept;
    return kept != 0u;
}

}  // namespace galaxy::render