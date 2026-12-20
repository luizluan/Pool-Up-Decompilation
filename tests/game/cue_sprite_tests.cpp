// Cue sprite tests: FUN_00402050 (source composition), FUN_00402420
// (render angle and placement) and FUN_004026f0 (quadrant pick and the
// three anti-aliased shears). Expected values follow the recovered
// instructions; with the original MSF the real cue bitmaps are rendered.

#include <poolup/game/cue_sprite.h>
#include <poolup/resources/image_decoder.h>
#include <poolup/resources/msf_reader.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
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

using namespace poolup::game;

std::vector<std::byte> read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::vector<char> raw((std::istreambuf_iterator<char>(in)),
                          std::istreambuf_iterator<char>());
    std::vector<std::byte> out(raw.size());
    for (std::size_t i = 0; i < raw.size(); ++i) out[i] = static_cast<std::byte>(raw[i]);
    return out;
}

}  // namespace

int main() {
    // --- Angle (0x402420, 0x4026f0 prologue) --------------------------------
    {
        check(cue_render_angle(0.0f) == 45.0f, "aim angle 0 renders at 45");
        const CueAngle a = normalize_cue_angle(100.0f);
        check(a.quadrant == 1 && a.degrees == 10.0f, "100 → quadrant 1, 10°");
        const CueAngle b = normalize_cue_angle(400.0f);
        check(b.quadrant == 0 && b.degrees == 40.0f, "400 → quadrant 0, 40°");
        const CueAngle c = normalize_cue_angle(-50.0f);
        check(c.quadrant == 3 && c.degrees == 40.0f, "-50 → 310 → quadrant 3, 40°");
        const CueAngle d = normalize_cue_angle(45.0f);
        check(d.quadrant == 0 && d.degrees == 45.0f, "45 stays in quadrant 0");
    }

    // --- Rotation at 0°: the one-neighbour shift of fraction 0 -------------
    {
        // Palette: index 0 black (key), index 5 red.
        std::vector<std::uint8_t> rgb(256 * 3, 0);
        rgb[5 * 3] = 255;
        const Palette16 pal = make_palette16(rgb);
        std::vector<std::uint8_t> inverse(0x10000, 0);
        inverse[0xf800] = 9;  // red in RGB565
        IndexedBitmap src;
        src.width = 4;
        src.height = 4;  // square: W' = w·s + h·c swaps non-square sizes
        src.pixels.assign(16, 0);
        src.pixels[1 * 4 + 1] = 5;  // (x 1, y 1)
        const CueImage out = rotate_cue(src, 0.0f, 0, pal, inverse);
        check(out.width == 4 && out.height == 4, "0°: size unchanged");
        int opaque = 0;
        for (auto a : out.alpha) opaque += a != 0;
        check(opaque == 1 && out.alpha[0 * 4 + 3] == 0x3f && out.index[3] == 9,
              "0°: fraction 0 takes the previous neighbour (x + 2, y - 1)");
    }

    // --- Placement (0x40248a) -----------------------------------------------
    {
        const CuePlacement p = place_cue(100.0f, 200.0f, 12.0f, 0.0f, 100.0f, 50, 30);
        // x = ftol(1·(50 + 12) + 100 - 25 + 0.5) = 137; y = ftol(0 + 200 - 15 + 0.5) = 185.
        check(p.x == 137 && p.y == 185, "cue centre at ball + (diag/2 + L)·(cos, sin)");
        check(cue_diagonal(196, 196) == static_cast<float>(std::sqrt(76832.0)),
              "diagonal of newcuebl");
    }

    // --- Real cue bitmaps ---------------------------------------------------
    std::filesystem::path msf_path =
        std::filesystem::path(POOLUP_SOURCE_DIR) / "web" / "PoolEmUp.MSF";
    if (const char* env = std::getenv("POOLUP_MSF")) msf_path = env;
    const auto msf = read_file(msf_path);
    poolup::resources::msf::MsfsArchive archive;
    if (!msf.empty() && poolup::resources::msf::inspect_msf(msf, archive) ==
                            poolup::resources::msf::MsfsError::ok) {
        const auto block = [&](std::uint16_t id) {
            std::vector<std::byte> data;
            const auto index = poolup::resources::msf::find_entry_by_id(archive, id);
            if (index) (void)poolup::resources::msf::extract_entry(msf, archive, *index, data);
            return data;
        };
        const auto rcx = block(100);
        poolup::resources::decode::RcxPalette palette;
        (void)poolup::resources::decode::decode_rcx(rcx, palette);
        const int key = find_palette_colour(palette.rgb, 0, 0, 0);
        check(key == 0xcb, "first black palette index is 0xcb (newcuebl fill)");

        const auto raw = [&](std::uint16_t id, int header) {
            IndexedBitmap b;
            const auto data = block(id);
            if (data.size() < static_cast<std::size_t>(header)) return b;
            b.width = static_cast<int>(static_cast<std::uint8_t>(data[0])) |
                      (static_cast<int>(static_cast<std::uint8_t>(data[1])) << 8);
            const auto hh = static_cast<std::int16_t>(
                static_cast<std::uint16_t>(static_cast<std::uint8_t>(data[2])) |
                (static_cast<std::uint16_t>(static_cast<std::uint8_t>(data[3])) << 8));
            b.height = hh < 0 ? -hh : hh;
            const std::size_t n = static_cast<std::size_t>(b.width) * b.height;
            if (data.size() < header + n) return IndexedBitmap{};
            b.pixels.resize(n);
            for (std::size_t i = 0; i < n; ++i)
                b.pixels[i] = static_cast<std::uint8_t>(data[header + i]);
            return b;
        };
        // Row order. Every bitmap object keeps its rows bottom-up (0x41e5f0
        // sets +0xb = 1; 0x41ea30 reads row H - 1 - y). 0x41d670 reads the
        // RIW rows in file order and flips them (0x423c60) only when
        // (height < 0) != +0xb. RAX masks keep file order (0x41d000) and are
        // read top-down (0x41d120, 0x41f350 case 8).
        const auto signed_height = [&](std::uint16_t id) {
            const auto data = block(id);
            if (data.size() < 4) return std::int16_t{0};
            return static_cast<std::int16_t>(
                static_cast<std::uint16_t>(static_cast<std::uint8_t>(data[2])) |
                (static_cast<std::uint16_t>(static_cast<std::uint8_t>(data[3])) << 8));
        };
        bool heights_negative = signed_height(kCueBlankId) < 0;
        for (std::uint16_t q = 0; q < 4; ++q) {
            heights_negative =
                heights_negative &&
                signed_height(static_cast<std::uint16_t>(kCueBitmapId + q)) < 0 &&
                signed_height(static_cast<std::uint16_t>(4010 + q)) < 0;
        }
        check(heights_negative,
              "cue RIWs 4000-4003, 4020 and RAX 4010-4013 store negative heights: "
              "0x41d670 keeps the RIW file rows as the bottom-up memory rows");

        // 0x41f350 case 8 pairs bottom-up memory row y with mask row H - 1 - y.
        // The data agrees: each mask covers its cue only in that pairing.
        for (std::uint16_t q = 0; q < 4; ++q) {
            const IndexedBitmap c = raw(static_cast<std::uint16_t>(kCueBitmapId + q), 18);
            const IndexedBitmap m = raw(static_cast<std::uint16_t>(4010 + q), 6);
            if (c.pixels.empty() || m.pixels.size() != c.pixels.size()) {
                check(false, "cue bitmap and mask sizes match");
                continue;
            }
            std::array<int, 256> histogram{};
            for (auto p : c.pixels) ++histogram[p];
            const auto background = static_cast<std::uint8_t>(
                std::max_element(histogram.begin(), histogram.end()) - histogram.begin());
            int same = 0;
            int paired = 0;
            for (int y = 0; y < c.height; ++y) {
                for (int x = 0; x < c.width; ++x) {
                    const bool on = c.pixels[y * c.width + x] != background;
                    same += on == (m.pixels[y * c.width + x] != 0);
                    paired += on == (m.pixels[(c.height - 1 - y) * c.width + x] != 0);
                }
            }
            // Measured on 2026-12-12: 37,972 of 38,416 against 33,770-33,772.
            check(paired > same + 4000 && paired * 100 > c.width * c.height * 98,
                  "mask " + std::to_string(4010 + q) +
                      " covers its cue with rows paired y ↔ H - 1 - y");
        }

        const IndexedBitmap blank = raw(kCueBlankId, 18);
        const IndexedBitmap cue = raw(kCueBitmapId, 18);
        const IndexedBitmap mask = raw(4010, 6);
        check(blank.width == 196 && cue.width == 196 && mask.width == 196,
              "newcue1, newcuebl and newcueal are 196 × 196");
        const IndexedBitmap source = compose_cue_source(
            blank, cue, mask.pixels, palette.table_256x256, palette.table_128x256);
        int cue_pixels = 0;
        int background_pixels = 0;
        for (std::size_t i = 0; i < source.pixels.size(); ++i) {
            if (source.pixels[i] == 0xcb) continue;
            ++cue_pixels;
            background_pixels += cue.pixels[i] == 165;  // newcue1 background
        }
        check(cue_pixels > 2000, "composed source holds the cue over black");
        // Measured on 2026-12-12: 140 of 2,195 (the blended rim). Pairing the
        // mask in file order instead shows mostly background pixels.
        check(background_pixels * 10 < cue_pixels,
              "composed source shows cue pixels, not the newcue1 background");

        // In bottom-up memory rows newcue1 runs from the bottom right to the
        // top left of the screen. +45° (aim angle 0) lays it horizontal,
        // -45° vertical.
        const auto box = [&](float deg, int& bw, int& bh) {
            const CueImage im = rotate_cue(source, deg, static_cast<std::uint8_t>(key),
                                           make_palette16(palette.rgb),
                                           palette.table_256x256);
            int x0 = 1 << 20, y0 = 1 << 20, x1 = -1, y1 = -1;
            for (int yy = 0; yy < im.height; ++yy)
                for (int xx = 0; xx < im.width; ++xx)
                    if (im.alpha[static_cast<std::size_t>(yy) * im.width + xx]) {
                        x0 = std::min(x0, xx); x1 = std::max(x1, xx);
                        y0 = std::min(y0, yy); y1 = std::max(y1, yy);
                    }
            bw = x1 - x0 + 1;
            bh = y1 - y0 + 1;
        };
        int bw = 0, bh = 0;
        box(45.0f, bw, bh);
        check(bh < 20 && bw > 250, "+45° turns newcue1 horizontal");
        box(-45.0f, bw, bh);
        check(bw < 20 && bh > 250, "-45° turns newcue1 vertical");
        const CueAngle angle = normalize_cue_angle(cue_render_angle(0.0f));
        const CueImage image = rotate_cue(source, angle.degrees,
                                          static_cast<std::uint8_t>(key),
                                          make_palette16(palette.rgb),
                                          palette.table_256x256);
        // 45°: W' = ftol(196·s + .5) + ftol(196·c + .5) = 139 + 139.
        check(image.width == 278 && image.height == 278,
              "45° render is 278 × 278 (newcue5 is 13 × 278)");
        int visible = 0;
        for (auto a : image.alpha) visible += a != 0;
        check(visible > cue_pixels / 2, "rotated cue keeps its pixels");
    } else {
        std::cout << "SKIP: original MSF not found\n";
    }

    if (failures == 0) {
        std::cout << "All cue sprite tests passed.\n";
        return 0;
    }
    std::cout << failures << " cue sprite test(s) failed.\n";
    return 1;
}
