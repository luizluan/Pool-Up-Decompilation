#ifndef POOLUP_GAME_CURSOR_H
#define POOLUP_GAME_CURSOR_H

// ============================================================================
// Mouse cursor selection — port of FUN_0042df80 and its callers.
//
// FUN_0042df80 @0x42df80 — set cursor: id 0 becomes DAT_0047139c (never
//                          written, so 0 → LoadCursorA(NULL, IDC_ARROW));
//                          ids below 32000 come from the executable's
//                          RT_GROUP_CURSOR resources. SetCursor runs only
//                          when the id differs from DAT_0045f620 (initial
//                          0xffff, .data).
// FUN_00419dd0 @0x419dd0 — widget vtable+0x3c (WM_SETCURSOR): asks the
//                          widget holding the mouse capture (0x46aae0,
//                          set by mouse down 0x40ba61) through vtable+0x98;
//                          otherwise applies the widget's own +0x48.
// FUN_0040bb90 @0x40bb90 — cue widget vtable+0x98: states 5 and 6 → 0x6f,
//                          state 1 → 0x69, otherwise not handled.
// 0x40bc23               — cue update in state 5 with hover or force: 0x6f.
// FUN_0041b570 @0x41b570 — button vtable+0x98 with +0x3b: 0x69, or 0x6a
//                          while it holds the capture.
// 0x40d27e, 0x4109ae, 0x410d37, 0x41458d, 0x4176ce — menu buttons set
//                          +0x48 = 0x6b.
// 0x40abb1               — start-up: ShowCursor(1), then cursor 0.
// ============================================================================

#include <cstdint>

namespace poolup::game {

inline constexpr std::uint16_t kCursorDefault = 0;     // IDC_ARROW
inline constexpr std::uint16_t kCursorOpenHand = 0x69;
inline constexpr std::uint16_t kCursorClosedHand = 0x6a;
inline constexpr std::uint16_t kCursorPointingHand = 0x6b;
inline constexpr std::uint16_t kCursorCrossHair = 0x6f;

class CursorTracker {
public:
    // FUN_0042df80: returns true when the host must change the cursor.
    bool select(std::uint16_t id) noexcept {
        if (id == 0) {
            id = kDefaultId;  // DAT_0047139c
        }
        if (id == current_) {
            return false;
        }
        current_ = id;
        return true;
    }
    [[nodiscard]] std::uint16_t current() const noexcept { return current_; }

private:
    static constexpr std::uint16_t kDefaultId = 0;  // DAT_0047139c (.bss)
    std::uint16_t current_ = 0xffff;                // DAT_0045f620
};

} // namespace poolup::game

#endif // POOLUP_GAME_CURSOR_H
