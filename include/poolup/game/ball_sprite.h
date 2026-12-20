#ifndef POOLUP_GAME_BALL_SPRITE_H
#define POOLUP_GAME_BALL_SPRITE_H

// ============================================================================
// Ball sprite — port of the original 15 x 15 ball renderer.
//
// FUN_00401160 @0x401160 — sprite constructor (group, draw mode 8)
// FUN_00401a10 @0x401a10 — texture selection (ID table at 0x45157c)
// FUN_00401b10 @0x401b10 — shared tables, MSF IDs 3200 to 3260
// FUN_00401910 @0x401910 — draw mode: 8 = alpha mask, 1 = color key
// FUN_00401650 @0x401650 — orientation to texture offsets and position
// FUN_00401400 @0x401400 — indexed sampling into the 15 x 15 bitmap
//
// Every MSF block below is copied raw (FUN_00424a60) into a buffer of
// exactly its block size.
// ============================================================================

#include <poolup/game/orientation.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace poolup::game {

inline constexpr int kBallSpriteSize = 15;
inline constexpr int kBallSpritePixels = kBallSpriteSize * kBallSpriteSize;
// 0x8100 bytes: 256 columns × 129 rows of palette indices.
inline constexpr std::size_t kBallTextureBytes = 0x8100;

// MSF identifiers loaded by FUN_00401b10 and FUN_00401a10.
inline constexpr std::uint16_t kTransformTableId = 3200;  // "transfor"
inline constexpr std::uint16_t kPixelBaseTableId = 3210;  // "alphabet"
inline constexpr std::uint16_t kAlphaRowBeginId = 3220;   // "alpharow"
inline constexpr std::uint16_t kAlphaRowEndId = 3230;     // "alpharow"
inline constexpr std::uint16_t kIndexRowBeginId = 3240;   // "indexrow"
inline constexpr std::uint16_t kIndexRowEndId = 3250;     // "indexrow"
inline constexpr std::uint16_t kAlphaMaskId = 3260;       // "ballalph"
inline constexpr std::uint16_t kBonusTextureId = 3160;    // "ballbonu"

// Alpha mask value of a fully covered pixel (6-bit alpha).
inline constexpr std::uint8_t kAlphaOpaque = 0x3f;

// Shared tables of FUN_00401b10.
struct BallSpriteTables {
    std::vector<std::int32_t> transform;   // 3200: 0x8100 entries
    std::vector<std::int32_t> pixel_base;  // 3210: 225 entries
    // Draw mode 8 (FUN_00401910): rows from 3220 to 3230, alpha mask 3260.
    std::array<std::int32_t, kBallSpriteSize> alpha_row_begin{};
    std::array<std::int32_t, kBallSpriteSize> alpha_row_end{};
    // Draw mode 1: rows from 3240 to 3250 with color key 0xfd.
    std::array<std::int32_t, kBallSpriteSize> index_row_begin{};
    std::array<std::int32_t, kBallSpriteSize> index_row_end{};
    std::array<std::uint8_t, kBallSpritePixels> alpha{};
};

enum class BallSpriteError : std::uint8_t {
    ok = 0,
    bad_size = 1,
    out_of_range = 2,
};

// Parses the raw MSF blocks. Rejects wrong sizes and any table value that
// would index outside the texture or the transform table.
[[nodiscard]] BallSpriteError parse_ball_sprite_tables(
    std::span<const std::byte> transform, std::span<const std::byte> pixel_base,
    std::span<const std::byte> alpha_row_begin,
    std::span<const std::byte> alpha_row_end,
    std::span<const std::byte> index_row_begin,
    std::span<const std::byte> index_row_end,
    std::span<const std::byte> alpha_mask, BallSpriteTables& out);

// FUN_00401160: the group the sprite keeps at +0x84. A negative group is
// derived from the ball number: 0 → 1, 1..7 → 2, 8 → 4, 9..15 → 3.
[[nodiscard]] int ball_sprite_group(int number, int group) noexcept;

// FUN_00401a10: MSF texture ID. Group 5 selects 3160; otherwise the ID
// table at 0x45157c gives 3000 + 10 * number for balls 0 to 15.
[[nodiscard]] std::uint16_t ball_texture_id(int number, int group) noexcept;

// FUN_00401650: top-left corner of the sprite, ftol(x - 7), ftol(y - 7)
// with 7.0f at 0x4516bc, stored as shorts.
struct SpritePosition {
    std::int16_t x = 0;
    std::int16_t y = 0;
};
[[nodiscard]] SpritePosition ball_sprite_position(float x, float y) noexcept;

// FUN_00401400, branch with +0xb1 clear: fills `pixels` (15 × 15 palette
// indices in memory row order) inside the draw-mode-8 row bounds. Pixels
// outside the bounds keep their previous value.
void sample_ball_sprite(const BallSpriteTables& tables,
                        std::span<const std::uint8_t> texture,
                        const TextureOffsets& offsets,
                        std::span<std::uint8_t, kBallSpritePixels> pixels);

// Row order of the drawn sprite. The sprite bitmap is bottom-up (FUN_00401160
// creates it through FUN_0041d230 → FUN_0041e4c0, +0xb = 1), and 0x401400
// writes memory row r at pixels + r·stride. Mask 3260 is a mask object
// (vtable 0x454664) that the mode 8 blit reads top-down (FUN_0041f350 case
// 8). Screen row v therefore shows memory row 14 - v with mask row v.
[[nodiscard]] constexpr int ball_sprite_memory_row(int screen_row) noexcept {
    return kBallSpriteSize - 1 - screen_row;
}

// Alpha blend of draw mode 8 onto an 8 bpp destination (FUN_0041f350, case
// 8 with an 8-bit target, 0x421bc2 and the 4-pixel loop after it). The
// tables belong to the global palette object (FUN_0041ca60), loaded from the
// RCX block by FUN_0041be40:
//   palette+0x1c `inverse`: 0x10000 bytes, RGB565 → nearest palette index
//                (rebuilt by FUN_0041bf90 when the RCX lacks it)
//   palette+0x24 `weights`: 0x8000 bytes, 64 × 256 little-endian words,
//                the RGB565 value of colour c weighted by alpha a
// Result: alpha 0 → dst; 0x3f → src; otherwise
//   inverse[weights[a][src] + weights[0x3f - a][dst]].
// Returns dst when a table is missing or the sum leaves the inverse table.
[[nodiscard]] std::uint8_t blend_alpha_index(
    std::span<const std::uint8_t> inverse, std::span<const std::uint8_t> weights,
    std::uint8_t src, std::uint8_t dst, std::uint8_t alpha) noexcept;

} // namespace poolup::game

#endif // POOLUP_GAME_BALL_SPRITE_H
