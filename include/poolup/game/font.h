#ifndef POOLUP_GAME_FONT_H
#define POOLUP_GAME_FONT_H

// ============================================================================
// Bitmap font of the game — port of the width data of the font object.
//
// FUN_004310d0 @0x4310d0 — font constructor: loads the glyph atlas (MSF
//                          5709 "letterss" or 5710 "letters") and reads the
//                          metrics of 5711 "fontdata".
// FUN_00425... @0x425490  — MSF entry lookup by id (record stride 0x16:
//                          id, type fourcc, offset at +0xe, size at +0x12).
// FUN_00424b20 @0x424b20  — reads 256 16-bit advances from the font data.
// FUN_00430f80 @0x430f80  — text extent; still being traced.
// FUN_004264b0 @0x4264b0  — draws a string through the font vtable +0x10.
//
// The font data entry is: ushort at +0x130, ushort height at +0x132, then
// 256 ushort advances. The constructor keeps only the low byte of each
// advance at +0x30 (a byte store) and builds prefix sums at +0x144: the
// atlas x of glyph c, because the glyphs are packed horizontally in the
// 880 x 16 atlas. The 256 widths of the original MSF add up to exactly 880.
//
// Not ported yet: the text object (0x431ae0), the extent function
// (0x430f80) and the draw function (font vtable +0x10 via 0x4264b0).
// ============================================================================

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace poolup::game::font {

// 0x4310d0: MSF ids used by the Hall of Fame fonts 0x164d/0x164e/0x164f.
inline constexpr std::uint16_t kLettersSmallId = 0x164d;  // 5709 letterss
inline constexpr std::uint16_t kLettersId = 0x164e;       // 5710 letters
inline constexpr std::uint16_t kFontDataId = 0x164f;      // 5711 fontdata

inline constexpr int kGlyphCount = 256;

// One glyph of a text run (0x431840): the atlas column, its width and the
// destination left edge. Glyphs with width 0 are not drawn.
struct Glyph {
    int source_x = 0;  // +0x144: atlas column
    int width = 0;     // +0x30: advance
    int x = 0;         // destination left, from the pen
};

// Indexed pixels of one glyph, in the atlas row order as stored (the RIW is
// bottom-up; the screen mapping is the renderer's business).
struct GlyphImage {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;  // height rows of `width` bytes
};

// An indexed destination, top-down rows of `width` bytes.
struct Surface {
    int width = 0;
    int height = 0;
    std::span<std::uint8_t> pixels;
};

// Width data of one font.
struct Metrics {
    // +0x130 and +0x132 as read from the font data. 0x430f80 later
    // overwrites both with the ascent/descent of the text object, so their
    // final meaning is still untraced; the second word of the original data
    // is 16, the atlas height.
    int first = 0;
    int height = 0;
    // +0x30: low byte of each 16-bit advance.
    std::array<std::uint8_t, kGlyphCount> width{};
    // +0x144: prefix sums of the advances, i.e. the atlas column of a glyph.
    std::array<int, kGlyphCount> x{};

    // Reads a 5711 "fontdata" entry. Shorter data leaves zeroes.
    [[nodiscard]] static Metrics parse(std::span<const std::uint8_t> data);

    // Width of the packed atlas: x of the last glyph plus its advance.
    [[nodiscard]] int atlas_width() const {
        return x[kGlyphCount - 1] + width[kGlyphCount - 1];
    }

    // FUN_00431800 (font vtable +0x10, called by the text object at
    // 0x426500): sum of the advances, stopping at a NUL byte or after
    // text.size() characters.
    [[nodiscard]] int text_width(std::string_view text) const;

    // Glyph run of 0x431840 from a pen at pen_x. The vertical span and the
    // blit mode of the original are still untraced.
    [[nodiscard]] std::vector<Glyph> layout_text(std::string_view text,
                                                int pen_x = 0) const;

    // Copies the glyph cell [x(char), x(char) + width(char)) x [0, height)
    // out of an atlas of `atlas_width` columns. Empty for a zero-width glyph.
    [[nodiscard]] GlyphImage extract_glyph(
        std::span<const std::uint8_t> atlas, int atlas_width, char c) const;

    // 0x431840: draws text at (x, top) into a top-down indexed surface.
    // The atlas rows are stored bottom-up, so screen row r is memory row
    // height-1-r. Returns the pen after the text.
    // UNVERIFIED mode: every pixel is copied (opaque). The atlas has no mask
    // and its background matches the UI background colours; the bitmap draw
    // mode of the original is still untraced (see docs/HANDOFF.md).
    int draw_text(std::span<const std::uint8_t> atlas, int atlas_width,
                  const Surface& destination, int x, int top,
                  std::string_view text) const;
};

} // namespace poolup::game::font

#endif // POOLUP_GAME_FONT_H
