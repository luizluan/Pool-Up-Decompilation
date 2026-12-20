#ifndef POOLUP_GAME_WEDSTRIJD_H
#define POOLUP_GAME_WEDSTRIJD_H

// Wedstrijd screen 0x2008 (Dutch: "match" or "competition"; the bitmaps are
// named "wedstrij" and "wedinstr", i.e. the competition rules and
// instruction pages). Class tag 0x696e, constructor 0x414260, activation hook
// (vtable +0xa0) 0x4142e0, event handler (sink vtable +0x20) 0x414640.
//
// The hook builds, in this order (id, bitmap, x, y, layer):
//   0x3001  1000 poolgame            (0,0)      layer 1   parent: root
//   0x3123  5100 menu8grn            (0,0)      layer 2
//   0x3124  7000 wedstrij 432 x 337  (0x66,6)   layer 3
//   0x3122  button 7005/7006/7007    (0x1da,0x13c) layer 0xd   (0x42b570)
//   0x311b  button 7010/7011/7012    (0x1ef,0x13c) layer 0xe
//   0x3149  7001 wedinstr 418 x 235  (0x6f,0x4c) layer 4, hidden
//   0x314a  7002 wedinstr            (0x6f,0x4c) layer 5, hidden
//   0x314b  7003 wedinstr            (0x6f,0x4c) layer 6, hidden
//   0x311c  Menu tab 5000, 0x3118 catcher, 0x311d panel (shared furniture)
// The handler only knows event 0x15 (button click) with the two button ids;
// the page counter lives at sink +0x24 (screen +0x70), starts at 0 and stays
// between 0 and 3 (jump table 0x4147c4).

#include <array>
#include <cstdint>

namespace poolup::game::wedstrijd {

inline constexpr std::uint16_t kScreenId = 0x2008;
inline constexpr std::uint32_t kClassTag = 0x696e;

inline constexpr std::uint16_t kTitleId = 0x3124;
inline constexpr std::uint16_t kPreviousButtonId = 0x3122;  // page - 1
inline constexpr std::uint16_t kNextButtonId = 0x311b;      // page + 1
inline constexpr std::uint16_t kFirstPageId = 0x3149;       // pages 1..3

inline constexpr int kLastPage = 3;

inline constexpr std::uint16_t kTitleBitmap = 7000;
inline constexpr std::array<std::uint16_t, 3> kPageBitmaps{7001, 7002, 7003};
inline constexpr std::array<std::uint16_t, 3> kPageIds{0x3149, 0x314a, 0x314b};
inline constexpr std::array<int, 3> kPageLayers{4, 5, 6};

inline constexpr int kTitleX = 0x66;
inline constexpr int kTitleY = 6;
inline constexpr int kTitleLayer = 3;
inline constexpr int kPageX = 0x6f;
inline constexpr int kPageY = 0x4c;

struct ButtonSpec {
    std::uint16_t id;
    std::uint16_t up;
    std::uint16_t pressed;
    std::uint16_t highlight;
    int x;
    int y;
    int layer;
};

// 0x42b570(id, up, pressed, highlight, hover = 0, x, y, layer, ...).
inline constexpr std::array<ButtonSpec, 2> kButtons{{
    {kPreviousButtonId, 7005, 7006, 7007, 0x1da, 0x13c, 0xd},
    {kNextButtonId, 7010, 7011, 7012, 0x1ef, 0x13c, 0xe},
}};

class Pager {
public:
    [[nodiscard]] int page() const noexcept { return page_; }

    // 0x414640 event 0x15: returns true when the id belongs to the screen
    // (the handler answers 1 even when the page does not change). `changed`
    // reports a page change, which re-applies the page widgets.
    bool on_button(std::uint16_t id, bool& changed) noexcept;

    // Pages 1..3 show 0x3149, 0x314a, 0x314b; page 0 shows none (0x4146b8..).
    [[nodiscard]] bool page_visible(int index) const noexcept {
        return index >= 0 && index < 3 && page_ == index + 1;
    }

private:
    int page_ = 0;  // sink +0x24
};

} // namespace poolup::game::wedstrijd

#endif // POOLUP_GAME_WEDSTRIJD_H
