#ifndef POOLUP_GAME_INTRO_H
#define POOLUP_GAME_INTRO_H

// ============================================================================
// Intro screen 0x2007 state machine (event 0x22 handler 0x414c0a) and the
// animated elements it creates (classes 0x42e040/0x42e700/0x42eb80).
//
// Every advance increments +0x2c, applies the two redirects (0x100c ->
// 0x100d, 0x1010 -> 0x1011) and dispatches through jump table 0x41537c
// (state - 0x1003). Five bodies are reused:
// - pure delay 0x414dc6: one-shot timer from 0x453594[+0x34], +0x34 grows;
// - slide 0x4151fa (0x1004, 0x1008): a 0x42eb80 element that slides a region
//   of the intro1 bitmap (handler +0x24) into place;
// - fade 0x415162 (0x1006): a 0x42e700 element that fades in a region of the
//   same bitmap;
// - full-screen bitmap 0x414e40 (0x100a, 0x100e, 0x1012): 802 intro2, or 804
//   intro5 for 0x1012, with a hold timer;
// - bitmap pair 0x414fa9 (0x100b, 0x100f): two 0x42e700 fades of the logo
//   bitmaps, +0x38 grows twice.
// After 0x1012 the fall-through 0x41529e sends event 0x59 (screen 0x2000).
//
// The 0x42eb80 and 0x42e700 classes are NOT text: they hold a bitmap (+0x64)
// and rectangles. Their timing (0x42e200 start, 0x42e290 tick), the slide
// geometry (0x42eb80 constructor, 0x42ed70 paint) and the fade alpha
// (0x42e890) are ported here without any drawing; the blit itself
// (0x41f350 mode 4, 0x41a1c0 origin, 0x403a80 rect helper) is not ported.
// ============================================================================

#include <array>
#include <cstdint>

namespace poolup::game::intro {

// What the state body at 0x1003..0x1012 does.
enum class Body : std::uint8_t {
    delay,       // 0x414dc6
    fade,        // 0x415162 (0x1006, 0x7c-byte 0x42e700 element)
    slide,       // 0x4151fa (0x1004, 0x1008, 0x90-byte 0x42eb80 element)
    fullscreen,  // 0x414e40
    pair,        // 0x414fa9
    end,         // 0x41529e
};

// Which element class a state creates.
enum class ElementKind : std::uint8_t {
    none,
    slide,  // 0x42eb80, paint 0x42ed70
    fade,   // 0x42e700, paint 0x42e890
};

struct Rect {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
};

// 0x453524 (X), 0x453540 (Y), 0x45355c (W), 0x453578 (H): four arrays of seven
// dwords read at the same index; the element rect is (X, Y, X + W, Y + H)
// (0x414fcd..0x414fd9). The earlier note that read W/H as 12/125/204/... was
// wrong: those are H. 0x4535b8 is the animation duration in milliseconds and
// 0x4535d8 the slide alignment.
inline constexpr std::array<int, 7> kElementX{248, 273, 0, 282, 229, 264, 238};
inline constexpr std::array<int, 7> kElementY{0, 108, 162, 78, 148, 78, 148};
inline constexpr std::array<int, 7> kElementW{140, 88, 478, 130, 194, 130, 194};
inline constexpr std::array<int, 7> kElementH{94, 16, 125, 12, 204, 12, 220};
inline constexpr std::array<std::uint32_t, 7> kElementDurations{
    500, 800, 1000, 800, 1200, 800, 1200};
inline constexpr std::array<int, 7> kSlideAlignments{3, 0, 1, 0, 0, 0, 0};

[[nodiscard]] constexpr Rect element_rect(std::size_t index) noexcept {
    return Rect{kElementX[index], kElementY[index],
                kElementX[index] + kElementW[index],
                kElementY[index] + kElementH[index]};
}

// One element the state body creates.
struct ElementPlan {
    ElementKind kind = ElementKind::none;
    std::uint32_t id = 0;           // registered id (0x42aa60), also the 0x22 arg
    std::uint32_t table_index = 0;  // +0x38 at creation
    std::uint16_t bitmap = 0;       // MSF id, 0 = the intro1 object (+0x24)
    std::uint32_t duration_ms = 0;  // element +0x2c
    int alignment = 0;              // slide only (0x4535d8)
};

struct Step {
    std::uint32_t state = 0;       // +0x2c after increment and redirects
    Body body = Body::end;
    std::uint32_t timer_ms = 0;    // one-shot timer posted as event 0x55
    std::uint32_t element_index = 0;  // +0x38 for the first element
    int element_count = 0;        // +0x38 entries consumed by this state
    std::array<ElementPlan, 2> elements{};
    std::uint16_t bitmap = 0;      // +0x30 for full-screen states
    bool end_event = false;       // emits 0x59
};

// 0x453594: delay table read by the pure-delay body through +0x34.
inline constexpr std::array<std::uint32_t, 8> kDelays{
    0, 1500, 1500, 1500, 1000, 1000, 1000, 50};

// Jump table 0x41537c, index = state - 0x1003.
inline constexpr std::array<Body, 16> kStateBodies{
    Body::delay,       // 0x1003
    Body::slide,       // 0x1004
    Body::delay,       // 0x1005
    Body::fade,        // 0x1006
    Body::delay,       // 0x1007
    Body::slide,       // 0x1008
    Body::delay,       // 0x1009
    Body::fullscreen,  // 0x100a
    Body::pair,        // 0x100b
    Body::end,         // 0x100c (redirected before dispatch)
    Body::delay,       // 0x100d
    Body::fullscreen,  // 0x100e
    Body::pair,        // 0x100f
    Body::end,         // 0x1010 (redirected before dispatch)
    Body::delay,       // 0x1011
    Body::fullscreen,  // 0x1012
};

class IntroStateMachine {
public:
    // Event 2 (first activation) sets +0x2c = 0x1002 before re-entering the
    // 0x22 handler; the constructor starts there.
    IntroStateMachine() = default;

    // 0x22: increments +0x2c, redirects, dispatches. `skip_flag` is byte
    // +0x3c of the handler (screen +0x88). The constructor clears it
    // (0x414850) and nothing in the executable writes it afterwards, so the
    // original always runs with `false`; the parameter stays only to document
    // the 0x1012 branch (2000 ms when set).
    [[nodiscard]] Step advance(bool skip_flag);

    [[nodiscard]] std::uint32_t state() const noexcept { return state_; }
    [[nodiscard]] std::uint32_t delay_index() const noexcept {
        return delay_index_;
    }
    [[nodiscard]] std::uint32_t element_index() const noexcept {
        return element_index_;
    }

private:
    std::uint32_t state_ = 0x1002;      // +0x2c
    std::uint32_t delay_index_ = 0;     // +0x34
    std::uint32_t element_index_ = 0;   // +0x38
};

// ---------------------------------------------------------------------------
// Element timing: 0x42e200 (start) and 0x42e290 (tick, vtable +4), for the
// configuration every intro element uses: timed mode (+0x1c = 1), forward
// direction (+0x24 = 1), loop mode 0 (+0x20 = 0) and no step (+0x30 = 0).
// The other branches of 0x42e290 (step mode, ping-pong, loop) are not used by
// the intro and are not ported.
// ---------------------------------------------------------------------------
struct TickResult {
    bool repaint = false;   // +0x28 changed: vtable +0xc(dc, cur, total)
    bool finished = false;  // end reached: event 0x22 with the element id
};

class ElementTimeline {
public:
    // total = +0x2c (0x4535b8[i]).
    explicit ElementTimeline(std::uint32_t total_ms) noexcept : total_(total_ms) {}

    // 0x42e200: when inactive, activate and set the start time to
    // `now - cur` (+0x34); the intro starts every element at once.
    void start(std::uint32_t now) noexcept;

    // 0x42e290: elapsed = now - start clamped to [0, total]; at the total the
    // element stops, disables itself (+0x3c &= +0x1d, which is 0) and reports
    // `finished` so the screen can send event 0x22.
    [[nodiscard]] TickResult tick(std::uint32_t now) noexcept;

    // vtable +0x1c (0x42f0b0): +0x28 = value. The 0x100c/0x1010 cleanup uses
    // the total (0x414cbd, 0x414d08) before it hides the elements.
    void complete() noexcept { current_ = total_; }
    // 0x42e610(0): +0x3c = 0 for every element.
    void disable() noexcept { enabled_ = false; }

    [[nodiscard]] std::uint32_t current() const noexcept { return current_; }
    [[nodiscard]] std::uint32_t total() const noexcept { return total_; }
    [[nodiscard]] bool enabled() const noexcept { return enabled_; }
    [[nodiscard]] bool active() const noexcept { return active_; }

private:
    std::uint32_t total_ = 0;      // +0x2c
    std::uint32_t current_ = 0;    // +0x28
    std::uint32_t start_ = 0;      // +0x34
    bool enabled_ = true;          // +0x3c
    bool active_ = false;          // +8, set by start
};

// ---------------------------------------------------------------------------
// Slide element (0x42eb80 constructor, 0x42ed70 paint).
// ---------------------------------------------------------------------------
struct SlideOffsets {
    int x = 0;  // +0x88
    int y = 0;  // +0x8c
};

// Alignment 1: left - right; 2: right - left; 3: top - bottom; 4: bottom -
// top; anything else 0 (0x42eb80 tail).
[[nodiscard]] SlideOffsets slide_offsets(const Rect& dest, int alignment) noexcept;

struct SlidePaint {
    Rect dest;     // absolute rectangle to draw (slid rect clipped to the rect)
    int shift_x = 0;  // source pixel (sx, sy) lands at (sx + shift_x, sy + shift_y)
    int shift_y = 0;
};

// 0x42ed70: the offsets shrink linearly, off * (total - cur) / total with C
// division. The slid rect is the absolute element rect (dest + origin from
// 0x41a1c0) moved by that amount, then clipped to the absolute rect. The
// source is placed by (slid.left - src.left, slid.top - src.top).
[[nodiscard]] SlidePaint slide_paint(const Rect& dest, const Rect& src,
                                     const SlideOffsets& offsets,
                                     std::uint32_t cur, std::uint32_t total,
                                     int origin_x, int origin_y) noexcept;

// ---------------------------------------------------------------------------
// Fade element (0x42e890): alpha = base + (0x3f - base) * cur / total, where
// base is the type-4 header byte stored at +0x78 (0 when absent). The blend
// is draw mode 4 of 0x41f350.
// ---------------------------------------------------------------------------
[[nodiscard]] std::uint8_t fade_alpha(int base, std::uint32_t cur,
                                      std::uint32_t total) noexcept;

} // namespace poolup::game::intro

#endif // POOLUP_GAME_INTRO_H
