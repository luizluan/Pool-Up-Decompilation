// Wedstrijd screen 0x2008: constants and page logic compared with the
// original executable when it is present (hook 0x4142e0, handler 0x414640,
// jump table 0x4147c4).

#include <poolup/game/wedstrijd.h>

#include <cstdint>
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
    if (!condition) ++failures;
}

std::vector<std::uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(in)),
                                    std::istreambuf_iterator<char>());
}

std::uint32_t u32(const std::vector<std::uint8_t>& d, std::uint32_t va) {
    const std::size_t at = va - 0x400000;
    return d[at] | (d[at + 1] << 8) | (d[at + 2] << 16) |
           (static_cast<std::uint32_t>(d[at + 3]) << 24);
}

// `push imm32` (0x68) at `va`.
bool push32(const std::vector<std::uint8_t>& d, std::uint32_t va,
            std::uint32_t value) {
    return d[va - 0x400000] == 0x68 && u32(d, va + 1) == value;
}
// `push imm8` (0x6a) at `va`.
bool push8(const std::vector<std::uint8_t>& d, std::uint32_t va,
           std::uint8_t value) {
    return d[va - 0x400000] == 0x6a && d[va - 0x400000 + 1] == value;
}

using namespace poolup::game::wedstrijd;

void logic_tests() {
    Pager pager;
    bool changed = true;
    check(pager.page() == 0, "page starts at 0 (+0x70 = 0, ctor 0x414260)");
    for (int i = 0; i < 3; ++i) check(!pager.page_visible(i), "page 0 shows no instruction page");

    check(pager.on_button(kPreviousButtonId, changed) && !changed && pager.page() == 0,
          "0x3122 at page 0 is handled without a change (0x414677)");
    check(!pager.on_button(0x3144, changed) && !changed,
          "other ids are not handled (0x414665)");

    check(pager.on_button(kNextButtonId, changed) && changed && pager.page() == 1,
          "0x311b moves to page 1");
    check(pager.page_visible(0) && !pager.page_visible(1) && !pager.page_visible(2),
          "page 1 shows 0x3149 only (0x4146ee)");
    (void)pager.on_button(kNextButtonId, changed);
    check(pager.page() == 2 && !pager.page_visible(0) && pager.page_visible(1) &&
              !pager.page_visible(2),
          "page 2 shows 0x314a only (0x414709)");
    (void)pager.on_button(kNextButtonId, changed);
    check(pager.page() == 3 && pager.page_visible(2) && !pager.page_visible(0) &&
              !pager.page_visible(1),
          "page 3 shows 0x314b only (0x41475a)");
    check(pager.on_button(kNextButtonId, changed) && !changed && pager.page() == 3,
          "0x311b at page 3 is handled without a change (0x414686)");
    (void)pager.on_button(kPreviousButtonId, changed);
    check(changed && pager.page() == 2, "0x3122 moves back one page");
    (void)pager.on_button(kPreviousButtonId, changed);
    (void)pager.on_button(kPreviousButtonId, changed);
    check(pager.page() == 0 && !pager.page_visible(0), "back at page 0 hides every page");
}

void exe_tests(const std::vector<std::uint8_t>& d) {
    // Handler 0x414640: event 0x15, ids 0x311b / 0x3122, page cap 3.
    check(d[0x414645 - 0x400000] == 0x83 && d[0x414646 - 0x400000] == 0xf8 &&
              d[0x414647 - 0x400000] == 0x15,
          "handler compares the event with 0x15 (0x414645)");
    check(u32(d, 0x41465a) == kNextButtonId, "handler subtracts 0x311b (0x414658)");
    check(u32(d, 0x41466c) == kPreviousButtonId, "handler compares with 0x3122 (0x41466b)");
    check(u32(d, 0x414680) == kNextButtonId, "handler compares with 0x311b (0x41467f)");
    check(d[0x414689 - 0x400000] == 0x03, "page cap 3 for 0x311b (0x414686)");

    // Jump table 0x4147c4: four pages, index bounded by 3.
    check(u32(d, 0x4147c4) == 0x4146b8 && u32(d, 0x4147c8) == 0x4146ee &&
              u32(d, 0x4147cc) == 0x414709 && u32(d, 0x4147d0) == 0x41475a,
          "jump table 0x4147c4 has the four page targets");
    check(d[0x4146aa - 0x400000] == 0x03, "table index bounded by 3 (0x4146a8)");

    // Hook 0x4142e0.
    check(push32(d, 0x41432a, 0x3001) && push32(d, 0x414325, 1000),
          "0x3001 shows bitmap 1000");
    check(push32(d, 0x414367, 0x3123) && push32(d, 0x414362, 5100) &&
              push8(d, 0x41435c, 2),
          "0x3123 shows bitmap 5100 on layer 2");
    check(push32(d, 0x4143a4, kTitleId) && push32(d, 0x41439f, kTitleBitmap) &&
              push8(d, 0x414399, kTitleLayer) && push8(d, 0x41439b, kTitleY) &&
              push8(d, 0x41439d, kTitleX),
          "0x3124 shows 7000 at (0x66,6) on layer 3");

    // 0x42b570(id, up, pressed, highlight, 0, x, y, layer): pushed in reverse.
    const ButtonSpec& previous = kButtons[0];
    check(push32(d, 0x4143f3, previous.id) && push32(d, 0x4143ee, previous.up) &&
              push32(d, 0x4143e9, previous.pressed) &&
              push32(d, 0x4143e4, previous.highlight),
          "button 0x3122 bitmaps 7005/7006/7007");
    check(push32(d, 0x4143dd, previous.x) && push32(d, 0x4143d8, previous.y) &&
              push8(d, 0x4143d6, static_cast<std::uint8_t>(previous.layer)),
          "button 0x3122 at (0x1da,0x13c) layer 0xd");
    const ButtonSpec& next = kButtons[1];
    check(push32(d, 0x414442, next.id) && push32(d, 0x41443d, next.up) &&
              push32(d, 0x414438, next.pressed) && push32(d, 0x414433, next.highlight),
          "button 0x311b bitmaps 7010/7011/7012");
    check(push32(d, 0x41442c, next.x) && push32(d, 0x414427, next.y) &&
              push8(d, 0x414425, static_cast<std::uint8_t>(next.layer)),
          "button 0x311b at (0x1ef,0x13c) layer 0xe");

    // Instruction pages: layer, y, x, bitmap, id.
    const std::uint32_t at[3] = {0x414474, 0x4144c4, 0x414514};
    for (int i = 0; i < 3; ++i) {
        const auto k = static_cast<std::size_t>(i);
        check(push8(d, at[i], static_cast<std::uint8_t>(kPageLayers[k])) &&
                  push8(d, at[i] + 2, kPageY) && push8(d, at[i] + 4, kPageX) &&
                  push32(d, at[i] + 6, kPageBitmaps[k]) &&
                  push32(d, at[i] + 11, kPageIds[k]),
              "instruction page " + std::to_string(i + 1) +
                  " id, bitmap, layer and position");
    }
}
} // namespace

int main() {
    logic_tests();
    const auto exe = read_file(std::filesystem::path(POOLUP_SOURCE_DIR) / "Pool 'm Up" /
                               "Pool 'm Up.exe");
    if (exe.size() < 0x15000) {
        std::cout << "SKIP: original executable not found.\n";
    } else {
        exe_tests(exe);
    }
    std::cout << (failures == 0 ? "\nAll tests passed.\n" : "\nTests failed.\n");
    return failures == 0 ? 0 : 1;
}
