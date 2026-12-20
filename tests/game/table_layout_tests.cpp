// Table layout tests: the rail and pocket tables read by the table widget
// constructor (0x40f55e, 0x40f5ba) and the RIW mask reference of
// FUN_0041d670. When the original executable and MSF are present, the
// constants are compared with their bytes.

#include <poolup/game/table_layout.h>
#include <poolup/resources/msf_reader.h>

#include <algorithm>
#include <array>
#include <cstdint>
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
    if (!in) {
        return {};
    }
    std::vector<char> raw((std::istreambuf_iterator<char>(in)),
                          std::istreambuf_iterator<char>());
    std::vector<std::byte> out(raw.size());
    for (std::size_t i = 0; i < raw.size(); ++i) {
        out[i] = static_cast<std::byte>(raw[i]);
    }
    return out;
}

std::int32_t read_i32(const std::vector<std::byte>& data, std::size_t at) {
    std::uint32_t v = 0;
    for (int i = 3; i >= 0; --i) {
        v = (v << 8) | static_cast<std::uint8_t>(data[at + static_cast<std::size_t>(i)]);
    }
    return static_cast<std::int32_t>(v);
}

}  // namespace

int main() {
    // --- RIW mask reference (FUN_0041d670) ----------------------------------
    {
        std::vector<std::byte> header(0x12, std::byte{0});
        check(!riw_mask_id(header).has_value(), "no flag: no mask");
        header[0xe] = std::byte{8};
        header[0xf] = std::byte{20};
        header[0x10] = std::byte{10};
        check(riw_mask_id(header) == std::optional<std::uint16_t>{2010},
              "flag 8: mask id = byte[0xf] * 100 + byte[0x10]");
        header[0xe] = std::byte{0};
        check(!riw_mask_id(header).has_value(), "id without the flag is ignored");
        check(!riw_mask_id(std::span<const std::byte>(header.data(), 4)).has_value(),
              "short header: no mask");
    }

    // --- Layout against the original executable -----------------------------
    const std::filesystem::path root = POOLUP_SOURCE_DIR;
    const auto exe = read_file(root / "Pool 'm Up" / "Pool 'm Up.exe");
    if (exe.size() > 0x528a4) {
        // .rdata maps at file offset = VA - 0x400000.
        bool rails = true;
        for (std::size_t i = 0; i < kTableRails.size(); ++i) {
            rails = rails &&
                    read_i32(exe, 0x5282c + i * 4) == kTableRails[i].bitmap_id &&
                    read_i32(exe, 0x5283c + i * 4) == kTableRails[i].x &&
                    read_i32(exe, 0x5284c + i * 4) == kTableRails[i].y;
        }
        check(rails, "rails match 0x45282c / 0x45283c / 0x45284c");
        bool pockets = true;
        for (std::size_t i = 0; i < kTablePockets.size(); ++i) {
            pockets = pockets &&
                      read_i32(exe, 0x5285c + i * 4) == kTablePockets[i].bitmap_id &&
                      read_i32(exe, 0x52874 + i * 4) == kTablePockets[i].x &&
                      read_i32(exe, 0x5288c + i * 4) == kTablePockets[i].y;
        }
        check(pockets, "pockets match 0x45285c / 0x452874 / 0x45288c");
    } else {
        std::cout << "SKIP: original executable not found\n";
    }

    // --- Mask references in the original MSF --------------------------------
    std::filesystem::path msf_path = root / "web" / "PoolEmUp.MSF";
    if (const char* env = std::getenv("POOLUP_MSF")) {
        msf_path = env;
    }
    const auto msf = read_file(msf_path);
    poolup::resources::msf::MsfsArchive archive;
    if (!msf.empty() &&
        poolup::resources::msf::inspect_msf(msf, archive) ==
            poolup::resources::msf::MsfsError::ok) {
        const auto mask_of = [&](std::uint16_t id) -> std::optional<std::uint16_t> {
            const auto index = poolup::resources::msf::find_entry_by_id(archive, id);
            std::vector<std::byte> data;
            if (!index || poolup::resources::msf::extract_entry(msf, archive, *index,
                                                                data) !=
                              poolup::resources::msf::MsfsError::ok) {
                return std::nullopt;
            }
            return riw_mask_id(data);
        };
        check(mask_of(2000) == std::optional<std::uint16_t>{2010} &&
                  mask_of(2003) == std::optional<std::uint16_t>{2013},
              "rails name masks 2010..2013");
        check(mask_of(2020) == std::optional<std::uint16_t>{2021} &&
                  mask_of(2045) == std::optional<std::uint16_t>{2046},
              "corner pockets name their masks");
        check(!mask_of(2025).has_value() && !mask_of(2040).has_value(),
              "middle pockets have no mask");
        check(mask_of(kBallShadowBitmap) == std::optional<std::uint16_t>{3311} &&
                  mask_of(kBallHighlightBitmap) == std::optional<std::uint16_t>{3301},
              "shadow and highlight name masks 3311 and 3301");

        // Row pairing of draw mode 8 (0x41f350 case 8): a RIW with a negative
        // height is kept in file order as bottom-up memory (0x41d670), the
        // RAX mask is read top-down (0x41d000), so RIW file row y meets mask
        // row H - 1 - y. Check that the asymmetric table masks cover their
        // bitmaps better in that pairing than in file order.
        const auto block = [&](std::uint16_t id) {
            std::vector<std::byte> data;
            const auto index = poolup::resources::msf::find_entry_by_id(archive, id);
            if (index) (void)poolup::resources::msf::extract_entry(msf, archive, *index, data);
            return data;
        };
        const auto pairing = [&](std::uint16_t riw_id, int& same, int& paired) {
            same = paired = 0;
            const auto riw = block(riw_id);
            const auto mask_id = riw_mask_id(riw);
            if (!mask_id || riw.size() < 18) return false;
            const auto rax = block(*mask_id);
            const int w = static_cast<int>(static_cast<std::uint8_t>(riw[0])) |
                          (static_cast<int>(static_cast<std::uint8_t>(riw[1])) << 8);
            const auto sh = static_cast<std::int16_t>(
                static_cast<std::uint16_t>(static_cast<std::uint8_t>(riw[2])) |
                (static_cast<std::uint16_t>(static_cast<std::uint8_t>(riw[3])) << 8));
            const int h = sh < 0 ? -sh : sh;
            const auto n = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
            if (sh >= 0 || riw.size() < 18 + n || rax.size() < 6 + n) return false;
            std::array<int, 256> histogram{};
            for (std::size_t i = 0; i < n; ++i) {
                ++histogram[static_cast<std::uint8_t>(riw[18 + i])];
            }
            const auto background =
                std::max_element(histogram.begin(), histogram.end()) - histogram.begin();
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    const bool on =
                        static_cast<std::uint8_t>(riw[18 + y * w + x]) != background;
                    same += on == (static_cast<std::uint8_t>(rax[6 + y * w + x]) != 0);
                    paired += on == (static_cast<std::uint8_t>(
                                         rax[6 + (h - 1 - y) * w + x]) != 0);
                }
            }
            return true;
        };
        // Measured on 2026-12-12 (paired against file order): 2002 18,059 vs
        // 16,575; 2020 339 vs 297; 2030 358 vs 322; 2035 339 vs 261;
        // 2045 341 vs 265.
        for (const std::uint16_t id : {2002, 2020, 2030, 2035, 2045}) {
            int same = 0;
            int paired = 0;
            check(pairing(id, same, paired) && paired > same + same / 20,
                  "RIW " + std::to_string(id) +
                      " meets its mask with rows paired y ↔ H - 1 - y");
        }
    } else {
        std::cout << "SKIP: original MSF not found\n";
    }

    // FUN_0040f760 layers and FUN_0040f8e0 offsets.
    {
        check(ball_layer(0) == 0x3e && ball_shadow_layer(0) == 11 &&
                  ball_highlight_layer(15) == 0x4e,
              "ball, shadow and highlight layers");
        // Cue ball start (445, 170) → widget (438, 163).
        const WidgetPoint s = ball_shadow_position(438, 163);
        // (13140 - 12610) / 1888 = 0; (4890 - 6705) / 948 = -1 (truncated).
        check(s.x == 438 && s.y == 162, "shadow at the cue ball start");
        const WidgetPoint h = ball_highlight_position(438, 163);
        // (17330 - 13140) / 1888 = 2; (8601 - 4890) / 948 = 3; both + 2.
        check(h.x == 442 && h.y == 168, "highlight at the cue ball start");
        const WidgetPoint far = ball_shadow_position(60, 30);
        // (1800 - 12610) / 1888 = -5; (900 - 6705) / 948 = -6.
        check(far.x == 55 && far.y == 24, "shadow on the far corner");
        // The magic constants 0x22b63cbf >> 40 and 0x8a42f871 >> 41 equal
        // division by 1888 and 948 over the screen range.
        bool same = true;
        for (std::int64_t n = -40000; n <= 40000; ++n) {
            std::int64_t hi8 = (n * 0x22b63cbfLL) >> 32;
            std::int64_t q8 = (hi8 >> 8);
            q8 += static_cast<std::int64_t>(static_cast<std::uint32_t>(q8) >> 31);
            std::int64_t hi9 = ((n * static_cast<std::int64_t>(static_cast<std::int32_t>(0x8a42f871u))) >> 32) + n;
            std::int64_t q9 = (hi9 >> 9);
            q9 += static_cast<std::int64_t>(static_cast<std::uint32_t>(q9) >> 31);
            if (q8 != n / 1888 || q9 != n / 948) { same = false; break; }
        }
        check(same, "magic divisions equal /1888 and /948");
    }

    if (failures == 0) {
        std::cout << "All table layout tests passed.\n";
        return 0;
    }
    std::cout << failures << " table layout test(s) failed.\n";
    return 1;
}
