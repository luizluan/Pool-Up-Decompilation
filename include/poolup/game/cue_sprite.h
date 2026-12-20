#ifndef POOLUP_GAME_CUE_SPRITE_H
#define POOLUP_GAME_CUE_SPRITE_H

// ============================================================================
// Cue sprite renderer — port of the cue view widget:
//   FUN_00402050  constructor: for each quadrant q, draws newcue(q+1)
//                 (4000 + q, with its RAX mask) over newcuebl (4020, filled
//                 with black) and keeps the result as the source of q.
//                 +0x80 = sqrt(w² + h²) of 4020.
//   FUN_00402420  per view update: re-renders when the angle changes and
//                 places the widget centre at ball + (cos, sin)·(diag/2 + L).
//   FUN_004026f0  rotation: quadrant pick, then three anti-aliased shears
//                 (x by tan(θ/2), y by sin θ, x by tan(θ/2)) with 1/64
//                 pixel steps, black (the colour key) as transparency, and
//                 a final RGB565 → palette lookup through the inverse table.
// Rows are in bitmap memory order, as the original processes them; the
// result has the same orientation as the source bitmaps.
// ============================================================================

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace poolup::game {

inline constexpr std::uint16_t kCueBitmapId = 4000;      // newcue1..4
inline constexpr std::uint16_t kCueBlankId = 4020;       // newcuebl (0xfb4)
inline constexpr int kCueQuadrants = 4;

struct IndexedBitmap {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;  // memory order, width bytes per row
};

struct CueImage {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> index;  // palette indices, memory order
    std::vector<std::uint8_t> alpha;  // 0..0x3f, same order
};

// FUN_0041c0f0: 16-bit palette (r, g, b) × 0x101 per index (cue +0xa5).
using Palette16 = std::array<std::array<std::uint16_t, 3>, 256>;
[[nodiscard]] Palette16 make_palette16(std::span<const std::uint8_t> rgb);

// FUN_0041c3c0: first palette index whose colour is exactly (r, g, b), or -1.
[[nodiscard]] int find_palette_colour(std::span<const std::uint8_t> rgb,
                                      std::uint8_t r, std::uint8_t g,
                                      std::uint8_t b) noexcept;

// FUN_00402050: newcue(q) drawn with its mask over newcuebl (mode 8 blend).
// `blank` and `cue` hold RIW rows in file order, which is the bottom-up
// memory order of the bitmap object (negative RIW heights, 0x41d670).
// `mask` holds RAX rows top-down (0x41d000). The mode 8 blit (0x41f350)
// walks a bottom-up source from memory row H - 1 - y while the mask walks
// from row y, so memory row y blends with mask row H - 1 - y. The result
// stays in bottom-up memory order, the order FUN_004026f0 rotates.
[[nodiscard]] IndexedBitmap compose_cue_source(
    const IndexedBitmap& blank, const IndexedBitmap& cue,
    std::span<const std::uint8_t> mask, std::span<const std::uint8_t> inverse,
    std::span<const std::uint8_t> weights);

// FUN_00402420: render angle = 45 - rad·180 / 3.14159265 (doubles).
[[nodiscard]] float cue_render_angle(float radians) noexcept;

struct CueAngle {
    float degrees = 0.0f;  // within [-45, 45]
    int quadrant = 0;
};
// FUN_004026f0 prologue.
[[nodiscard]] CueAngle normalize_cue_angle(float angle) noexcept;

// FUN_004026f0 body for one quadrant source. `key` is the transparent
// index (black).
[[nodiscard]] CueImage rotate_cue(const IndexedBitmap& source, float degrees,
                                  std::uint8_t key, const Palette16& palette,
                                  std::span<const std::uint8_t> inverse);

struct CuePlacement {
    int x = 0;
    int y = 0;
};
// FUN_00402420: widget origin for a cue image of width × height.
[[nodiscard]] CuePlacement place_cue(float ball_x, float ball_y, float length,
                                     float angle, float diagonal, int width,
                                     int height) noexcept;

// FUN_00402050: +0x80 = sqrt((float)(w·w + h·h)).
[[nodiscard]] float cue_diagonal(int width, int height) noexcept;

} // namespace poolup::game

#endif // POOLUP_GAME_CUE_SPRITE_H
