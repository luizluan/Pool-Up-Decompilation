#ifndef POOLUP_GAME_TABLE_LAYOUT_H
#define POOLUP_GAME_TABLE_LAYOUT_H

// ============================================================================
// Table widget layout — port of the data the table constructor reads.
//
// The table widget is created at 0x407c5b (and 0x408c0f) through
// FUN_0040f4d0 with id 0x301f, position (0x33, 0x14), layer 2 and size
// 0x220 × 0x12f. Its constructor creates bitmap children with
// FUN_0041af70(id, bitmap, x, y, layer, 0, 0, parent):
//   rails   (0x40f55e): ids 0x306f.., bitmaps 0x45282c, x 0x45283c,
//                       y 0x45284c, layers 0x5a..0x5d
//   pockets (0x40f5ba): ids 0x3074.., bitmaps 0x45285c, x 0x452874,
//                       y 0x45288c, layers 6..11
// Child positions are relative to the table widget. Higher layers draw
// later: pockets under the balls (layer 0x3e and down, 0x40f760), rails
// over them.
//
// A RIW header names its alpha mask: when byte 0xe has bit 3, the RAX id is
// byte[0xf] * 100 + byte[0x10] (FUN_0041d670, 0x41dd..). Masked bitmaps
// blend through draw mode 8 (FUN_0041f350, blend_alpha_index).
// ============================================================================

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace poolup::game {

struct TablePiece {
    std::uint16_t bitmap_id;
    int x;      // relative to the table widget
    int y;
    int layer;
};

inline constexpr int kTableX = 0x33;       // 0x407c51
inline constexpr int kTableY = 0x14;       // 0x407c4f
inline constexpr int kTableLayer = 2;      // 0x407c4d
inline constexpr int kTableWidth = 0x220;  // 0x407c42
inline constexpr int kTableHeight = 0x12f; // 0x407c3d

// Highest layer a ball uses (FUN_0040f760 starts at 0x3e and counts down).
inline constexpr int kBallLayerTop = 0x3e;

inline constexpr std::array<TablePiece, 4> kTableRails{{
    {2000, 0, 1, 0x5a},
    {2001, 510, 35, 0x5b},
    {2002, 0, 269, 0x5c},
    {2003, 0, 35, 0x5d},
}};

inline constexpr std::array<TablePiece, 6> kTablePockets{{
    {2020, 26, 28, 6},
    {2025, 257, 29, 7},
    {2030, 494, 28, 8},
    {2035, 494, 252, 9},
    {2040, 255, 256, 10},
    {2045, 26, 252, 11},
}};

// FUN_0040f760: three widgets per ball i. Ball 0x303b + i at layer 0x3e - i;
// shadow 0x3021 + i (bitmap 3310) at layer 11 + i; highlight 0x3055 + i
// (bitmap 3300) at layer 0x3f + i.
inline constexpr std::uint16_t kBallShadowBitmap = 3310;     // 0xcee
inline constexpr std::uint16_t kBallHighlightBitmap = 3300;  // 0xce4
[[nodiscard]] constexpr int ball_layer(int i) noexcept { return 0x3e - i; }
[[nodiscard]] constexpr int ball_shadow_layer(int i) noexcept { return 11 + i; }
[[nodiscard]] constexpr int ball_highlight_layer(int i) noexcept { return 0x3f + i; }

struct WidgetPoint {
    std::int16_t x = 0;
    std::int16_t y = 0;
};

// FUN_0040f8e0 (0x40fadc): the shadow follows the ball widget's absolute
// top-left (x, y), pushed away from (12610/30, 6705/30). The divisions are
// magic multiplications (0x22b63cbf >> 40, 0x8a42f871 >> 41), equal to C
// division by 1888 and 948 over the screen range.
[[nodiscard]] constexpr WidgetPoint ball_shadow_position(std::int16_t x,
                                                         std::int16_t y) noexcept {
    return {static_cast<std::int16_t>(x + (x * 30 - 0x3142) / 1888),
            static_cast<std::int16_t>(y + (y * 30 - 0x1a31) / 948)};
}

// FUN_0040f8e0 (0x40fb6f): the highlight moves the other way, plus 2.
[[nodiscard]] constexpr WidgetPoint ball_highlight_position(
    std::int16_t x, std::int16_t y) noexcept {
    return {static_cast<std::int16_t>(x + (0x43b2 - x * 30) / 1888 + 2),
            static_cast<std::int16_t>(y + (0x2199 - y * 30) / 948 + 2)};
}

// FUN_0041d670: mask id from the 18-byte RIW header, if it names one.
[[nodiscard]] inline std::optional<std::uint16_t> riw_mask_id(
    std::span<const std::byte> riw) noexcept {
    if (riw.size() < 0x12) {
        return std::nullopt;
    }
    const auto flags = static_cast<std::uint8_t>(riw[0xe]);
    const auto hi = static_cast<std::uint8_t>(riw[0xf]);
    const auto lo = static_cast<std::uint8_t>(riw[0x10]);
    const int id = hi * 100 + lo;
    if ((flags & 8) == 0 || id == 0) {
        return std::nullopt;
    }
    return static_cast<std::uint16_t>(id);
}

} // namespace poolup::game

#endif // POOLUP_GAME_TABLE_LAYOUT_H
