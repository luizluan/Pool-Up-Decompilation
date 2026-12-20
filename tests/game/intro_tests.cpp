// Intro screen 0x2007 state machine (0x414c0a). The step table, delay table
// and state bodies are compared with the original executable when it is
// present (jump table 0x41537c, delay table 0x453594).

#include <poolup/game/intro.h>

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

std::uint32_t read_u32(const std::vector<std::uint8_t>& data, std::size_t at) {
    return static_cast<std::uint32_t>(data[at]) |
           (static_cast<std::uint32_t>(data[at + 1]) << 8) |
           (static_cast<std::uint32_t>(data[at + 2]) << 16) |
           (static_cast<std::uint32_t>(data[at + 3]) << 24);
}

using namespace poolup::game::intro;

struct ExpectedStep {
    std::uint32_t state;
    Body body;
    std::uint32_t timer_ms;
    std::uint32_t element_index;
    int element_count;
    std::uint16_t bitmap;
    bool end_event;
};

// Read from the jump table, delay table and state bodies documented in
// docs/reverse-engineering/0x414b80-intro-state-machine.md.
const std::vector<ExpectedStep>& expected_steps(bool skip) {
    static const std::vector<ExpectedStep> normal{
        {0x1003, Body::delay, 0, 0, 0, 0, false},
        {0x1004, Body::slide, 0, 0, 1, 0, false},
        {0x1005, Body::delay, 1500, 0, 0, 0, false},
        {0x1006, Body::fade, 0, 1, 1, 0, false},
        {0x1007, Body::delay, 1500, 0, 0, 0, false},
        {0x1008, Body::slide, 0, 2, 1, 0, false},
        {0x1009, Body::delay, 1500, 0, 0, 0, false},
        {0x100a, Body::fullscreen, 2500, 0, 0, 802, false},
        {0x100b, Body::pair, 0, 3, 2, 0, false},
        {0x100d, Body::delay, 1000, 0, 0, 0, false},
        {0x100e, Body::fullscreen, 0, 0, 0, 802, false},
        {0x100f, Body::pair, 0, 5, 2, 0, false},
        {0x1011, Body::delay, 1000, 0, 0, 0, false},
        {0x1012, Body::fullscreen, 30000, 0, 0, 804, false},
        {0x1013, Body::end, 0, 0, 0, 0, true},
    };
    static const std::vector<ExpectedStep> skipped{
        {0x1003, Body::delay, 0, 0, 0, 0, false},
        {0x1004, Body::slide, 0, 0, 1, 0, false},
        {0x1005, Body::delay, 1500, 0, 0, 0, false},
        {0x1006, Body::fade, 0, 1, 1, 0, false},
        {0x1007, Body::delay, 1500, 0, 0, 0, false},
        {0x1008, Body::slide, 0, 2, 1, 0, false},
        {0x1009, Body::delay, 1500, 0, 0, 0, false},
        {0x100a, Body::fullscreen, 2500, 0, 0, 802, false},
        {0x100b, Body::pair, 0, 3, 2, 0, false},
        {0x100d, Body::delay, 1000, 0, 0, 0, false},
        {0x100e, Body::fullscreen, 0, 0, 0, 802, false},
        {0x100f, Body::pair, 0, 5, 2, 0, false},
        {0x1011, Body::delay, 1000, 0, 0, 0, false},
        {0x1012, Body::fullscreen, 2000, 0, 0, 804, false},
        {0x1013, Body::end, 0, 0, 0, 0, true},
    };
    return skip ? skipped : normal;
}

bool matches(const ExpectedStep& expected, const Step& step) {
    return expected.state == step.state && expected.body == step.body &&
           expected.timer_ms == step.timer_ms &&
           expected.element_index == step.element_index &&
           expected.element_count == step.element_count &&
           expected.bitmap == step.bitmap && expected.end_event == step.end_event;
}

std::string describe(const Step& step) {
    return "state 0x" + std::to_string(step.state) + " timer " +
           std::to_string(step.timer_ms);
}

} // namespace

int main() {
    // --- Tables against the executable -------------------------------------
    const std::filesystem::path root = POOLUP_SOURCE_DIR;
    const auto exe = read_file(root / "Pool 'm Up" / "Pool 'm Up.exe");
    if (exe.size() > 0x53598) {
        bool bodies = true;
        for (std::size_t i = 0; i < kStateBodies.size(); ++i) {
            const std::uint32_t target = read_u32(exe, 0x1537c + i * 4);
            Body expected = Body::end;
            switch (target) {
            case 0x414dc6: expected = Body::delay; break;
            case 0x415162: expected = Body::fade; break;
            case 0x4151fa: expected = Body::slide; break;
            case 0x414e40: expected = Body::fullscreen; break;
            case 0x414fa9: expected = Body::pair; break;
            case 0x41529e: expected = Body::end; break;
            default: break;
            }
            bodies = bodies && expected == kStateBodies[i];
        }
        check(bodies, "state bodies match jump table 0x41537c");

        bool delays = true;
        for (std::size_t i = 0; i < kDelays.size(); ++i) {
            delays = delays && read_u32(exe, 0x53594 + i * 4) == kDelays[i];
        }
        check(delays, "delay table matches 0x453594");
    } else {
        std::cout << "SKIP: original executable not found\n";
    }

    // --- Step sequence -----------------------------------------------------
    for (const bool skip : {false, true}) {
        IntroStateMachine machine;
        const auto& expected = expected_steps(skip);
        bool sequence = true;
        std::string first_bad;
        for (const ExpectedStep& want : expected) {
            const Step step = machine.advance(skip);
            if (!matches(want, step)) {
                sequence = false;
                if (first_bad.empty()) first_bad = describe(step);
            }
        }
        check(sequence,
              std::string("state sequence 0x1002 -> 0x1012 -> end") +
                  (skip ? " with the skip flag" : "") +
                  (first_bad.empty() ? "" : " (first mismatch " + first_bad + ")"));
    }

    // --- Element tables against the executable (0x453524..0x4535d8) ---------
    if (exe.size() > 0x535d8 + 7 * 4) {  // NOLINT: same exe as above
        bool tables = true;
        for (std::size_t i = 0; i < 7; ++i) {
            tables = tables &&
                     static_cast<int>(read_u32(exe, 0x53524 + i * 4)) == kElementX[i] &&
                     static_cast<int>(read_u32(exe, 0x53540 + i * 4)) == kElementY[i] &&
                     static_cast<int>(read_u32(exe, 0x5355c + i * 4)) == kElementW[i] &&
                     static_cast<int>(read_u32(exe, 0x53578 + i * 4)) == kElementH[i] &&
                     read_u32(exe, 0x535b8 + i * 4) == kElementDurations[i] &&
                     static_cast<int>(read_u32(exe, 0x535d8 + i * 4)) ==
                         kSlideAlignments[i];
        }
        check(tables, "element rect, duration and alignment tables match the exe");
    }

    // Rect i is (X, Y, X + W, Y + H); the two logo pairs match the RIW sizes
    // of intro31/41 (130 x 12) and the width of intro32/42 (194).
    check(element_rect(3).right - element_rect(3).left == 130 &&
              element_rect(3).bottom - element_rect(3).top == 12 &&
              element_rect(5).right - element_rect(5).left == 130 &&
              element_rect(4).right - element_rect(4).left == 194 &&
              element_rect(6).bottom - element_rect(6).top == 220,
          "element rects agree with the logo bitmap sizes");

    // --- Element plans emitted by the state machine -------------------------
    {
        IntroStateMachine machine;
        std::vector<Step> steps;
        for (int i = 0; i < 15; ++i) steps.push_back(machine.advance(false));
        // 0x4151fa (0x1004): slide of rect 0 from the top (alignment 3), 500 ms,
        // source = the intro1 object at handler +0x24, id = state.
        const Step& s1004 = steps[1];
        check(s1004.element_count == 1 &&
                  s1004.elements[0].kind == ElementKind::slide &&
                  s1004.elements[0].id == 0x1004 && s1004.elements[0].bitmap == 0 &&
                  s1004.elements[0].alignment == 3 &&
                  s1004.elements[0].duration_ms == 500,
              "state 0x1004 plans a 500 ms slide from the top");
        // 0x415162 (0x1006): fade of rect 1, 800 ms, same source.
        const Step& s1006 = steps[3];
        check(s1006.elements[0].kind == ElementKind::fade &&
                  s1006.elements[0].id == 0x1006 && s1006.elements[0].bitmap == 0 &&
                  s1006.elements[0].duration_ms == 800 &&
                  s1006.elements[0].table_index == 1,
              "state 0x1006 plans an 800 ms fade of rect 1");
        // 0x4151fa (0x1008): slide of rect 2 from the left (alignment 1), 1000 ms.
        const Step& s1008 = steps[5];
        check(s1008.elements[0].kind == ElementKind::slide &&
                  s1008.elements[0].alignment == 1 &&
                  s1008.elements[0].duration_ms == 1000 &&
                  s1008.elements[0].table_index == 2,
              "state 0x1008 plans a 1000 ms slide from the left");
        // 0x414fa9 (0x100b): first element id state + 1 with bitmap 831,
        // second id = state with bitmap 832; durations 800 and 1200 ms.
        const Step& s100b = steps[8];
        check(s100b.element_count == 2 &&
                  s100b.elements[0].kind == ElementKind::fade &&
                  s100b.elements[0].id == 0x100c &&
                  s100b.elements[0].bitmap == 831 &&
                  s100b.elements[0].duration_ms == 800 &&
                  s100b.elements[0].table_index == 3 &&
                  s100b.elements[1].id == 0x100b &&
                  s100b.elements[1].bitmap == 832 &&
                  s100b.elements[1].duration_ms == 1200 &&
                  s100b.elements[1].table_index == 4,
              "state 0x100b plans the intro31/intro32 fades");
        const Step& s100f = steps[11];
        check(s100f.elements[0].id == 0x1010 && s100f.elements[0].bitmap == 841 &&
                  s100f.elements[1].id == 0x100f && s100f.elements[1].bitmap == 842 &&
                  s100f.elements[0].table_index == 5 &&
                  s100f.elements[1].table_index == 6,
              "state 0x100f plans the intro41/intro42 fades");
    }

    // --- Element timeline (0x42e200 start, 0x42e290 tick) -------------------
    {
        ElementTimeline element(500);
        element.start(1000);
        TickResult t = element.tick(1000);  // elapsed 0: nothing changes
        check(!t.repaint && !t.finished && element.current() == 0,
              "a tick at the start time repaints nothing");
        t = element.tick(1200);
        check(t.repaint && !t.finished && element.current() == 200,
              "a tick repaints with the elapsed milliseconds");
        t = element.tick(1200);
        check(!t.repaint, "an unchanged value is not repainted");
        t = element.tick(5000);
        check(t.repaint && t.finished && element.current() == 500 &&
                  !element.enabled(),
              "the tick clamps to the total, finishes and disables the element");
        t = element.tick(6000);
        check(!t.repaint && !t.finished, "a disabled element ticks as a no-op");

        // Cleanup of 0x100c/0x1010 (vtable +0x1c then 0x42e610(0)).
        ElementTimeline cut(1200);
        cut.start(0);
        (void)cut.tick(800);
        cut.complete();
        cut.disable();
        check(cut.current() == 1200 && !cut.enabled(),
              "cleanup completes the element and disables it");

        // A zero-length element finishes on its first tick (edi == +0x2c).
        ElementTimeline zero(0);
        zero.start(10);
        t = zero.tick(10);
        check(t.finished && !zero.enabled(), "a zero-length element finishes at once");
    }

    // --- Slide geometry (0x42eb80 constructor and 0x42ed70 paint) ------------
    {
        const Rect rect{248, 0, 388, 94};
        // Alignment 3 slides from the top: y offset = top - bottom.
        const SlideOffsets top = slide_offsets(rect, 3);
        check(top.x == 0 && top.y == -94, "alignment 3 starts one height above");
        const SlideOffsets left = slide_offsets(rect, 1);
        check(left.x == -140 && left.y == 0, "alignment 1 starts one width left");
        const SlideOffsets right = slide_offsets(rect, 2);
        check(right.x == 140 && right.y == 0, "alignment 2 starts one width right");
        const SlideOffsets bottom = slide_offsets(rect, 4);
        check(bottom.x == 0 && bottom.y == 94, "alignment 4 starts one height below");
        const SlideOffsets none = slide_offsets(rect, 0);
        check(none.x == 0 && none.y == 0, "alignment 0 does not slide");

        // Painted rect: the slid rect clipped to the element rect.
        SlidePaint p = slide_paint(rect, rect, top, 0, 500, 0, 0);
        check(p.dest.top == 0 && p.dest.bottom == 0, "at cur 0 nothing is visible");
        p = slide_paint(rect, rect, top, 125, 500, 0, 0);
        // dy = -94 * 375 / 500 = -70 (truncated toward zero): 24 rows visible.
        check(p.dest.top == 0 && p.dest.bottom == 24 && p.dest.left == 248 &&
                  p.dest.right == 388,
              "a quarter in, the slid rect shows its bottom 24 rows");
        check(p.shift_y == -70 && p.shift_x == 0,
              "the source is placed by the current slide offset");
        p = slide_paint(rect, rect, top, 500, 500, 0, 0);
        check(p.dest.top == 0 && p.dest.bottom == 94 && p.shift_y == 0,
              "at the total the element rests on its rect");
        // The parent origin (0x41a1c0) moves both rects.
        p = slide_paint(rect, rect, left, 500, 500, 10, 20);
        check(p.dest.left == 258 && p.dest.top == 20 && p.dest.right == 398 &&
                  p.dest.bottom == 114,
              "the parent origin offsets the painted rect");
    }

    // --- Fade alpha (0x42e890) ----------------------------------------------
    check(fade_alpha(0, 0, 800) == 0 && fade_alpha(0, 400, 800) == 31 &&
              fade_alpha(0, 800, 800) == 63,
          "fade alpha ramps from 0 to 0x3f over the total");
    check(fade_alpha(10, 400, 800) == 36, "a header alpha base raises the start");

    // The skip flag is never written after the constructor, so the hold of
    // 0x1012 is the constant 30000 ms.
    {
        IntroStateMachine machine;
        Step step;
        for (int i = 0; i < 14; ++i) step = machine.advance(false);
        check(step.state == 0x1012 && step.timer_ms == 30000,
              "0x1012 holds 30000 ms while the skip flag stays clear");
    }

    // The redirect states never surface and the end event repeats if the
    // handler is advanced again (a fired timer can post 0x22 once more).
    {
        IntroStateMachine machine;
        bool saw_redirect = false;
        for (int i = 0; i < 20; ++i) {
            const Step step = machine.advance(false);
            saw_redirect = saw_redirect || step.state == 0x100c ||
                           step.state == 0x1010;
            if (i >= 15) {
                check(step.end_event,
                      "advancing after 0x1012 keeps emitting 0x59");
                break;
            }
        }
        check(!saw_redirect, "0x100c and 0x1010 are redirected before dispatch");
    }

    return failures == 0 ? 0 : 1;
}
