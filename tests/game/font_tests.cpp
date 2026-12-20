// Bitmap font width data tests: FUN_004310d0 (+0x30, +0x144) and
// FUN_00424b20, checked against the original font data 5711 and atlases
// 5709/5710 when the MSF is present.

#include <poolup/game/font.h>
#include <poolup/resources/image_decoder.h>
#include <poolup/resources/msf_reader.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <span>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << "\n";
    if (!condition) {
        ++failures;
    }
}

using poolup::game::font::Metrics;

std::filesystem::path msf_path() {
    if (const char* env = std::getenv("POOLUP_MSF")) {
        return env;
    }
    return std::filesystem::path(POOLUP_SOURCE_DIR) / "Pool 'm Up" / "Media" /
           "PoolEmUp.MSF";
}

std::vector<std::uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(file),
                                    std::istreambuf_iterator<char>());
}

void synthetic_tests() {
    // first = 0x1234, height = 0x10, advances 3, 5, 0x0107 (low byte 7).
    std::vector<std::uint8_t> data(4 + 256 * 2, 0);
    data[0] = 0x34;
    data[1] = 0x12;
    data[2] = 0x10;
    data[3] = 0x00;
    data[4] = 3;
    data[6] = 5;
    data[8] = 0x07;
    data[9] = 0x01;
    const Metrics metrics = Metrics::parse(data);
    check(metrics.first == 0x1234 && metrics.height == 0x10,
          "the first two words are kept (0x4310d0 +0x130/+0x132)");
    check(metrics.width[0] == 3 && metrics.width[1] == 5 &&
              metrics.width[2] == 7,
          "low byte of each advance (+0x30)");
    check(metrics.x[0] == 0 && metrics.x[1] == 3 && metrics.x[2] == 8 &&
              metrics.x[3] == 15,
          "prefix sums (+0x144)");
    check(metrics.atlas_width() == 15, "atlas width is the last x plus advance");
    check(metrics.text_width("") == 0 && metrics.text_width(std::string("\0A", 2)) == 0,
          "text width stops at NUL (0x431800)");
    check(metrics.text_width("A") == 0 && metrics.text_width(std::string(1, '\0')) == 0,
          "unknown glyphs have advance 0");

    // Glyph extraction from a 15 x 16 atlas with pixel = row * 15 + column.
    std::vector<std::uint8_t> atlas(15 * 16);
    for (int y = 0; y < 16; ++y) {
        for (int column = 0; column < 15; ++column) {
            atlas[static_cast<std::size_t>(y) * 15 + column] =
                static_cast<std::uint8_t>(y * 15 + column);
        }
    }
    const auto glyph = metrics.extract_glyph(atlas, 15, 1);
    check(glyph.width == 5 && glyph.height == 16 &&
              glyph.pixels[0] == 3 && glyph.pixels[4] == 7 &&
              glyph.pixels[15 * 5] == 3 + 15 * 15,
          "a glyph is the atlas cell at its x offset");
    const auto empty = metrics.extract_glyph(atlas, 15, 5);
    check(empty.width == 0 && empty.height == 0 && empty.pixels.empty(),
          "a zero-width glyph has no pixels");

    const Metrics short_data = Metrics::parse(std::vector<std::uint8_t>(3, 0xff));
    check(short_data.height == 0 && short_data.x[255] == 0,
          "truncated font data leaves zeroes");
}

void msf_tests() {
    const auto raw = read_file(msf_path());
    if (raw.empty()) {
        std::cout << "SKIP: MSF not found\n";
        return;
    }
    const std::span<const std::byte> msf(
        reinterpret_cast<const std::byte*>(raw.data()), raw.size());
    poolup::resources::msf::MsfsArchive archive;
    check(poolup::resources::msf::inspect_msf(msf, archive) ==
              poolup::resources::msf::MsfsError::ok,
          "MSF inspected");

    const auto entry =
        poolup::resources::msf::find_entry_by_id(archive, poolup::game::font::kFontDataId);
    check(entry.has_value(), "font data 5711 exists");
    Metrics metrics;
    if (entry) {
        std::vector<std::byte> data;
        check(poolup::resources::msf::extract_entry(msf, archive, *entry, data) ==
                  poolup::resources::msf::MsfsError::ok,
              "font data 5711 extracted");
        std::vector<std::uint8_t> bytes(data.size());
        for (std::size_t i = 0; i < data.size(); ++i) {
            bytes[i] = static_cast<std::uint8_t>(data[i]);
        }
        metrics = Metrics::parse(bytes);
        check(metrics.height == 16, "font data height is 16");
        check(metrics.width[' '] == 11 && metrics.width['0'] == 14 &&
                  metrics.width['A'] == 16 && metrics.width['m'] == 19,
              "glyph advances of the original font");
        check(metrics.x['0'] == 65 && metrics.x['A'] == 216 &&
                  metrics.x['m'] == 692,
              "glyph atlas columns of the original font");
        check(metrics.atlas_width() == 880,
              "the advances add up to the 880-pixel atlas");
        check(metrics.text_width("A") == 16 && metrics.text_width("Hello") == 52,
              "text width is the sum of the advances (0x431800)");
        check(metrics.text_width(std::string("A\0B", 3)) == 16,
              "text width stops at NUL (0x431800)");
        const auto run = metrics.layout_text("A0m", 10);
        check(run.size() == 3 && run[0].source_x == 216 && run[0].x == 10 &&
                  run[0].width == 16,
              "first glyph at the pen, atlas column of A (0x431840)");
        check(run[1].source_x == 65 && run[1].x == 26 && run[2].source_x == 692 &&
                  run[2].x == 40,
              "the pen advances by each width");
        check(metrics.layout_text("A\0m").size() == 1,
              "the glyph run stops at NUL");
    }

    // Both atlases are 880 x 16; the widths are the x positions inside them.
    const std::vector<std::uint8_t> palette(256 * 3, 0);
    for (const std::uint16_t id :
         {poolup::game::font::kLettersSmallId, poolup::game::font::kLettersId}) {
        const auto atlas =
            poolup::resources::msf::find_entry_by_id(archive, id);
        check(atlas.has_value(), "atlas " + std::to_string(id) + " exists");
        if (!atlas) continue;
        std::vector<std::byte> data;
        check(poolup::resources::msf::extract_entry(msf, archive, *atlas, data) ==
                  poolup::resources::msf::MsfsError::ok,
              "atlas " + std::to_string(id) + " extracted");
        poolup::resources::decode::DecodedImage image;
        check(poolup::resources::decode::decode_riw(data, palette, image) ==
                  poolup::resources::decode::ImageError::ok,
              "atlas " + std::to_string(id) + " decodes");
        check(image.width == 880 && image.height == 16,
              "atlas " + std::to_string(id) + " is 880 x 16");

        // Raw indexed pixels after the 18-byte RIW header, in stored
        // (bottom-up) row order.
        const std::vector<std::uint8_t> indexed(
            reinterpret_cast<const std::uint8_t*>(data.data()) + 18,
            reinterpret_cast<const std::uint8_t*>(data.data()) + data.size());
        bool cells_match = true;
        for (const char c : {'A', '0', 'm', ' '}) {
            const auto glyph = metrics.extract_glyph(indexed, 880, c);
            for (int y = 0; y < glyph.height; ++y) {
                for (int column = 0; column < glyph.width; ++column) {
                    cells_match =
                        cells_match &&
                        glyph.pixels[static_cast<std::size_t>(y) * glyph.width + column] ==
                            indexed[static_cast<std::size_t>(y) * 880 +
                                    metrics.x[static_cast<std::uint8_t>(c)] + column];
                }
            }
        }
        check(cells_match,
              "glyph cells are the atlas columns " + std::to_string(id));
        bool rows_match = true;
        for (int y = 0; y < 16; ++y) {
            std::size_t column = 0;
            for (int c = 0; c < 256; ++c) {
                const auto glyph = metrics.extract_glyph(
                    indexed, 880, static_cast<char>(c));
                for (int i = 0; i < glyph.width; ++i) {
                    rows_match =
                        rows_match &&
                        glyph.pixels[static_cast<std::size_t>(y) * glyph.width + i] ==
                            indexed[static_cast<std::size_t>(y) * 880 + column + i];
                }
                column += static_cast<std::size_t>(glyph.width);
            }
            rows_match = rows_match && column == 880;
        }
        check(rows_match,
              "all glyph cells tile the atlas row " + std::to_string(id));

        // The draw maps screen row r to the stored row height-1-r.
        std::vector<std::uint8_t> canvas(40 * 20, 0xff);
        const int pen = metrics.draw_text(indexed, 880, {40, 20, canvas}, 2, 3,
                                          "A");
        bool drawn = pen == 2 + 16;
        for (int row = 0; row < 16; ++row) {
            for (int column = 0; column < 16; ++column) {
                drawn = drawn &&
                        canvas[static_cast<std::size_t>(3 + row) * 40 + 2 + column] ==
                            indexed[static_cast<std::size_t>(15 - row) * 880 +
                                    216 + column];
            }
        }
        check(drawn,
              "text is blitted upright from the bottom-up atlas " +
                  std::to_string(id));

        std::vector<std::uint8_t> clipped(8 * 16, 0xee);
        metrics.draw_text(indexed, 880, {8, 16, clipped}, -8, 0, "A");
        check(clipped[0] == indexed[15 * 880 + 216 + 8],
              "glyph columns outside the surface are clipped");
    }
}

} // namespace

int main() {
    synthetic_tests();
    msf_tests();

    if (failures != 0) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "All font tests passed\n";
    return 0;
}
