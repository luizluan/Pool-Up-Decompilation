// ============================================================================
// Ball sprite — port of FUN_00401160, FUN_00401a10, FUN_00401b10,
// FUN_00401650 (position) and FUN_00401400 (sampling).
//
// Not ported yet:
//  - FUN_00401400 palette remap branch (+0xb1 set when ball+0x40 changes):
//    maps each texel through the display palette and the 4-5-4 inverse
//    colour table of FUN_0041ca60.
//
// The draw-mode-8 blit (FUN_0041b260 → 0x41e090 → 0x41f300 → 0x41f100 →
// FUN_0041f350) is ported as blend_alpha_index for an 8 bpp target.
// ============================================================================

#include <poolup/game/ball_sprite.h>

#include <cstring>

namespace poolup::game {
namespace {

// Ball texture IDs at 0x45157c (16 little-endian words).
constexpr std::array<std::uint16_t, 16> kBallTextureIds = {
    3000, 3010, 3020, 3030, 3040, 3050, 3060, 3070,
    3080, 3090, 3100, 3110, 3120, 3130, 3140, 3150};

// Largest offset FUN_00401650 can produce: ftol(2π · 256 / 2π).
constexpr std::int32_t kMaxOffset = 256;

std::int32_t read_i32(std::span<const std::byte> data, std::size_t index) {
    std::uint32_t value = 0;
    std::memcpy(&value, data.data() + index * 4, 4);
    // MSF data is little-endian; both targets are little-endian.
    return static_cast<std::int32_t>(value);
}

bool read_rows(std::span<const std::byte> data,
               std::array<std::int32_t, kBallSpriteSize>& out) {
    if (data.size() != out.size() * 4) {
        return false;
    }
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = read_i32(data, i);
    }
    return true;
}

bool rows_in_range(const std::array<std::int32_t, kBallSpriteSize>& begin,
                   const std::array<std::int32_t, kBallSpriteSize>& end) {
    for (std::size_t i = 0; i < begin.size(); ++i) {
        if (begin[i] < 0 || end[i] > kBallSpriteSize) {
            return false;
        }
    }
    return true;
}

} // namespace

BallSpriteError parse_ball_sprite_tables(
    std::span<const std::byte> transform, std::span<const std::byte> pixel_base,
    std::span<const std::byte> alpha_row_begin,
    std::span<const std::byte> alpha_row_end,
    std::span<const std::byte> index_row_begin,
    std::span<const std::byte> index_row_end,
    std::span<const std::byte> alpha_mask, BallSpriteTables& out) {
    // Allocation sizes in FUN_00401b10.
    if (transform.size() != 0x20400 || pixel_base.size() != 900 ||
        alpha_mask.size() != kBallSpritePixels) {
        return BallSpriteError::bad_size;
    }
    BallSpriteTables tables;
    if (!read_rows(alpha_row_begin, tables.alpha_row_begin) ||
        !read_rows(alpha_row_end, tables.alpha_row_end) ||
        !read_rows(index_row_begin, tables.index_row_begin) ||
        !read_rows(index_row_end, tables.index_row_end)) {
        return BallSpriteError::bad_size;
    }

    const auto entries = static_cast<std::int32_t>(transform.size() / 4);
    tables.transform.resize(static_cast<std::size_t>(entries));
    for (std::size_t i = 0; i < tables.transform.size(); ++i) {
        const std::int32_t value = read_i32(transform, i);
        // A transform value is used as T[value + offset] and as
        // texture[value + offset].
        if (value < 0 || value + kMaxOffset >= entries ||
            static_cast<std::size_t>(value + kMaxOffset) >= kBallTextureBytes) {
            return BallSpriteError::out_of_range;
        }
        tables.transform[i] = value;
    }

    tables.pixel_base.resize(kBallSpritePixels);
    for (std::size_t i = 0; i < tables.pixel_base.size(); ++i) {
        const std::int32_t value = read_i32(pixel_base, i);
        if (value < 0 || value + kMaxOffset >= entries) {
            return BallSpriteError::out_of_range;
        }
        tables.pixel_base[i] = value;
    }

    if (!rows_in_range(tables.alpha_row_begin, tables.alpha_row_end) ||
        !rows_in_range(tables.index_row_begin, tables.index_row_end)) {
        return BallSpriteError::out_of_range;
    }

    for (std::size_t i = 0; i < tables.alpha.size(); ++i) {
        tables.alpha[i] = static_cast<std::uint8_t>(alpha_mask[i]);
    }
    out = std::move(tables);
    return BallSpriteError::ok;
}

int ball_sprite_group(int number, int group) noexcept {
    if (group >= 0) {
        return group;
    }
    if (number == 0) {
        return 1;
    }
    if (number < 8) {
        return 2;
    }
    if (number == 8) {
        return 4;
    }
    if (number < 16) {
        return 3;
    }
    return group;  // The original leaves +0x84 negative.
}

std::uint16_t ball_texture_id(int number, int group) noexcept {
    if (group == 5) {
        return kBonusTextureId;
    }
    if (number < 0 || number >= static_cast<int>(kBallTextureIds.size())) {
        return 0;  // Outside the original table.
    }
    return kBallTextureIds[static_cast<std::size_t>(number)];
}

SpritePosition ball_sprite_position(float x, float y) noexcept {
    // 0x40189a: fld x; fsub 7.0f; __ftol; stored as a short.
    SpritePosition p;
    p.x = static_cast<std::int16_t>(
        static_cast<int>(static_cast<double>(x) - 7.0));
    p.y = static_cast<std::int16_t>(
        static_cast<int>(static_cast<double>(y) - 7.0));
    return p;
}

void sample_ball_sprite(const BallSpriteTables& tables,
                        std::span<const std::uint8_t> texture,
                        const TextureOffsets& offsets,
                        std::span<std::uint8_t, kBallSpritePixels> pixels) {
    const auto& t = tables.transform;
    if (texture.size() != kBallTextureBytes || t.empty() ||
        tables.pixel_base.size() != kBallSpritePixels) {
        return;
    }
    const auto in_table = [&](std::int64_t index) {
        return index >= 0 && index < static_cast<std::int64_t>(t.size());
    };
    // 0x401593: for each row, texel = texture[T[T[P[i] + o8c] + o90] + o88].
    for (int row = 0; row < kBallSpriteSize; ++row) {
        const auto r = static_cast<std::size_t>(row);
        for (int col = tables.alpha_row_begin[r]; col < tables.alpha_row_end[r];
             ++col) {
            const auto i = static_cast<std::size_t>(row * kBallSpriteSize + col);
            const std::int64_t first =
                static_cast<std::int64_t>(tables.pixel_base[i]) + offsets.first;
            if (!in_table(first)) continue;
            const std::int64_t second =
                static_cast<std::int64_t>(t[static_cast<std::size_t>(first)]) +
                offsets.second;
            if (!in_table(second)) continue;
            const std::int64_t texel =
                static_cast<std::int64_t>(t[static_cast<std::size_t>(second)]) +
                offsets.column;
            if (texel < 0 || texel >= static_cast<std::int64_t>(texture.size())) {
                continue;
            }
            pixels[i] = texture[static_cast<std::size_t>(texel)];
        }
    }
}

std::uint8_t blend_alpha_index(std::span<const std::uint8_t> inverse,
                               std::span<const std::uint8_t> weights,
                               std::uint8_t src, std::uint8_t dst,
                               std::uint8_t alpha) noexcept {
    if (alpha == 0) {
        return dst;
    }
    if (alpha == kAlphaOpaque) {
        return src;
    }
    if (inverse.size() != 0x10000 || weights.size() != 0x8000 ||
        alpha > kAlphaOpaque) {
        return dst;
    }
    const auto weight = [&](unsigned a, unsigned colour) {
        const std::size_t i = (a * 0x100u + colour) * 2u;
        return static_cast<unsigned>(weights[i]) |
               (static_cast<unsigned>(weights[i + 1]) << 8);
    };
    const unsigned sum =
        weight(alpha, src) + weight(static_cast<unsigned>(kAlphaOpaque - alpha), dst);
    if (sum >= inverse.size()) {
        return dst;
    }
    return inverse[sum];
}

} // namespace poolup::game
