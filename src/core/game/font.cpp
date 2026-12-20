// Bitmap font width data: FUN_004310d0 (+0x30 and +0x144 tables) through
// FUN_00424b20.

#include <poolup/game/font.h>

#include <cstddef>

namespace poolup::game::font {
namespace {

std::uint16_t read_le16(std::span<const std::uint8_t> data, std::size_t at) {
    return static_cast<std::uint16_t>(
        data[at] | (static_cast<std::uint16_t>(data[at + 1]) << 8));
}

} // namespace

int Metrics::text_width(std::string_view text) const {
    // 0x431800: add +0x30[byte] while the byte is not NUL and the length
    // counter has not run out.
    int total = 0;
    for (const char ch : text) {
        if (ch == '\0') break;
        total += width[static_cast<std::uint8_t>(ch)];
    }
    return total;
}

std::vector<Glyph> Metrics::layout_text(std::string_view text,
                                       int pen_x) const {
    // 0x431840: for each non-NUL character, source column +0x144[c], width
    // +0x30[c], then the pen advances by the width.
    std::vector<Glyph> run;
    for (const char ch : text) {
        if (ch == '\0') break;
        const auto glyph = static_cast<std::uint8_t>(ch);
        Glyph item;
        item.source_x = x[glyph];
        item.width = width[glyph];
        item.x = pen_x;
        pen_x += item.width;
        if (item.width > 0) run.push_back(item);
    }
    return run;
}

GlyphImage Metrics::extract_glyph(std::span<const std::uint8_t> atlas,
                                  int atlas_width, char c) const {
    GlyphImage image;
    const auto glyph = static_cast<std::uint8_t>(c);
    const int left = x[glyph];
    const int columns = width[glyph];
    const int rows = height;
    if (columns <= 0 || rows <= 0 || atlas_width < left + columns) {
        return image;
    }
    if (atlas.size() < static_cast<std::size_t>(atlas_width) *
                            static_cast<std::size_t>(rows)) {
        return image;
    }
    image.width = columns;
    image.height = rows;
    image.pixels.resize(static_cast<std::size_t>(columns) *
                        static_cast<std::size_t>(rows));
    for (int y = 0; y < rows; ++y) {
        for (int column = 0; column < columns; ++column) {
            image.pixels[static_cast<std::size_t>(y) * columns + column] =
                atlas[static_cast<std::size_t>(y) * atlas_width + left + column];
        }
    }
    return image;
}

int Metrics::draw_text(std::span<const std::uint8_t> atlas, int atlas_width,
                       const Surface& destination, int x, int top,
                       std::string_view text) const {
    int pen = x;
    for (const char ch : text) {
        if (ch == '\0') break;
        const GlyphImage glyph = extract_glyph(atlas, atlas_width, ch);
        for (int row = 0; row < glyph.height; ++row) {
            const int screen_y = top + row;
            if (screen_y < 0 || screen_y >= destination.height) continue;
            // RIW rows are bottom-up: screen row r is memory row h-1-r.
            const int memory_row = glyph.height - 1 - row;
            for (int column = 0; column < glyph.width; ++column) {
                const int screen_x = pen + column;
                if (screen_x < 0 || screen_x >= destination.width) continue;
                const auto at = static_cast<std::size_t>(screen_y) *
                                    destination.width +
                                screen_x;
                if (at >= destination.pixels.size()) continue;
                destination.pixels[at] =
                    glyph.pixels[static_cast<std::size_t>(memory_row) *
                                     glyph.width +
                                 column];
            }
        }
        pen += width[static_cast<std::uint8_t>(ch)];
    }
    return pen;
}

Metrics Metrics::parse(std::span<const std::uint8_t> data) {
    Metrics metrics;
    // 0x4310d0 reads 2 bytes into +0x130, 2 into +0x132, then 0x100 words
    // (0x424b20 with a count of 0x100).
    if (data.size() < 4 + static_cast<std::size_t>(kGlyphCount) * 2) {
        return metrics;
    }
    metrics.first = read_le16(data, 0);
    metrics.height = read_le16(data, 2);
    int at = 0;
    for (int glyph = 0; glyph < kGlyphCount; ++glyph) {
        // 0x4310d0 stores the low byte into +0x30.
        const std::uint16_t advance =
            read_le16(data, 4 + static_cast<std::size_t>(glyph) * 2);
        metrics.width[static_cast<std::size_t>(glyph)] =
            static_cast<std::uint8_t>(advance);
        metrics.x[static_cast<std::size_t>(glyph)] = at;
        at += metrics.width[static_cast<std::size_t>(glyph)];
    }
    return metrics;
}

} // namespace poolup::game::font
