#include <poolup/game/intro.h>

#include <algorithm>

namespace poolup::game::intro {

namespace {

// Element plan for state bodies that create elements. `index` is +0x38.
ElementPlan plan_region(ElementKind kind, std::uint32_t id, std::uint32_t index,
                        std::uint16_t bitmap) {
    ElementPlan plan;
    plan.kind = kind;
    plan.id = id;
    plan.table_index = index;
    plan.bitmap = bitmap;
    plan.duration_ms = kElementDurations[index];
    plan.alignment = kind == ElementKind::slide ? kSlideAlignments[index] : 0;
    return plan;
}

} // namespace

// 0x414c0a: +0x2c increments first; 0x414c74..0x414da6 redirects; then the
// jump table at 0x41537c selects the body.
Step IntroStateMachine::advance(bool skip_flag) {
    Step step;

    ++state_;
    if (state_ == 0x100c) state_ = 0x100d;
    if (state_ == 0x1010) state_ = 0x1011;
    step.state = state_;

    if (state_ < 0x1003 || state_ > 0x1012) {
        // 0x41529e: after 0x1012 the screen sends event 0x59.
        step.body = Body::end;
        step.end_event = state_ >= 0x1012;
        return step;
    }
    step.body = kStateBodies[static_cast<std::size_t>(state_ - 0x1003)];

    switch (step.body) {
    case Body::delay:
        // 0x414dc6: timer table[+0x34], then +0x34 grows.
        step.timer_ms = kDelays[delay_index_ < kDelays.size()
                                   ? delay_index_
                                   : kDelays.size() - 1];
        ++delay_index_;
        break;
    case Body::slide:
    case Body::fade: {
        // 0x4151fa / 0x415162: one element, id = state, source = the intro1
        // object at +0x24, rect and duration from the +0x38 tables.
        step.element_index = element_index_;
        step.element_count = 1;
        step.elements[0] = plan_region(
            step.body == Body::slide ? ElementKind::slide : ElementKind::fade,
            state_, element_index_, 0);
        ++element_index_;
        break;
    }
    case Body::pair: {
        // 0x414fa9: bitmap 0x33f/0x340 (831/832) for 0x100b, 0x349/0x34a
        // (841/842) for 0x100f. The first element takes id state + 1
        // (0x415051), the second id = state (0x41504b is `inc edx`, the second
        // push at 0x415122 is the state itself).
        const std::uint16_t first = state_ == 0x100b ? 0x33f : 0x349;
        step.element_index = element_index_;
        step.element_count = 2;
        step.elements[0] = plan_region(ElementKind::fade, state_ + 1,
                                       element_index_, first);
        step.elements[1] = plan_region(ElementKind::fade, state_,
                                       element_index_ + 1, first + 1);
        element_index_ += 2;
        break;
    }
    case Body::fullscreen:
        // 0x414e40: 802 by default, 804 for 0x1012; hold 2500 ms for 0x100a,
        // 0 ms for 0x100e, and 30000 ms (or 2000 ms once the skip flag is
        // set) for 0x1012.
        step.bitmap = state_ == 0x1012 ? 804 : 802;
        if (state_ == 0x100a) {
            step.timer_ms = 2500;
        } else if (state_ == 0x1012) {
            step.timer_ms = skip_flag ? 2000 : 30000;
        }
        break;
    case Body::end:
    default:
        break;
    }
    return step;
}

// 0x42e200: if the element is not active yet (vtable +0x20 = byte +8), set it
// active (vtable +8) and store the start time. Forward direction: start =
// now - current (+0x28, which is 0 for a new element).
void ElementTimeline::start(std::uint32_t now) noexcept {
    if (active_) return;
    active_ = true;
    start_ = now - current_;
}

// 0x42e290 for timed (+0x1c), forward (+0x24), loop mode 0, step 0.
TickResult ElementTimeline::tick(std::uint32_t now) noexcept {
    TickResult result;
    if (!enabled_) return result;  // 0x42e2ab: returns at once

    // 0x42e2eb..0x42e319: elapsed time, never below 0, never above the total.
    std::int64_t elapsed = static_cast<std::int64_t>(now) - static_cast<std::int64_t>(start_);
    if (elapsed < 0) elapsed = 0;
    const std::uint32_t value = elapsed > static_cast<std::int64_t>(total_)
                                    ? total_
                                    : static_cast<std::uint32_t>(elapsed);

    if (value == total_) {
        // 0x42e32b: restart the clock (+0x34 = GetTickCount), then loop mode 0
        // stops the element (vtable +0x14 -> vtable +8(0)) and flags it done.
        start_ = now;
        active_ = false;
        result.finished = true;
    }
    if (value != current_) {
        current_ = value;  // 0x42e3a1, then the paint call at 0x42e3f2
        result.repaint = true;
    }
    if (result.finished) {
        // 0x42e438: +0x3c = +0x3c && +0x1d; +0x1d is 0 (0x42e04c), so the
        // element disables itself before sending event 0x22.
        enabled_ = false;
    }
    return result;
}

// 0x42eb80: the offsets come from the (clamped) destination rect.
SlideOffsets slide_offsets(const Rect& dest, int alignment) noexcept {
    SlideOffsets offsets;
    if (alignment == 1) {
        offsets.x = dest.left - dest.right;
    } else if (alignment == 2) {
        offsets.x = dest.right - dest.left;
    }
    if (alignment == 3) {
        offsets.y = dest.top - dest.bottom;
    } else if (alignment == 4) {
        offsets.y = dest.bottom - dest.top;
    }
    return offsets;
}

// 0x42ed70: lines 0x42edbd..0x42ee7a of the disassembly.
SlidePaint slide_paint(const Rect& dest, const Rect& src,
                       const SlideOffsets& offsets, std::uint32_t cur,
                       std::uint32_t total, int origin_x, int origin_y) noexcept {
    SlidePaint paint;
    const Rect abs{dest.left + origin_x, dest.top + origin_y,
                   dest.right + origin_x, dest.bottom + origin_y};
    const int remaining = static_cast<int>(total) - static_cast<int>(cur);
    // imul / cdq / idiv: signed 32-bit, truncated toward zero.
    const int dx = total == 0 ? 0 : offsets.x * remaining / static_cast<int>(total);
    const int dy = total == 0 ? 0 : offsets.y * remaining / static_cast<int>(total);
    const Rect slid{abs.left + dx, abs.top + dy, abs.right + dx, abs.bottom + dy};

    paint.dest.left = std::max(abs.left, slid.left);
    paint.dest.top = std::max(abs.top, slid.top);
    paint.dest.right = std::min(abs.right, slid.right);
    paint.dest.bottom = std::min(abs.bottom, slid.bottom);
    paint.shift_x = slid.left - src.left;
    paint.shift_y = slid.top - src.top;
    return paint;
}

// 0x42e932..0x42e951: (0x3f - base) * cur / total + base, kept in a byte.
std::uint8_t fade_alpha(int base, std::uint32_t cur, std::uint32_t total) noexcept {
    const int span = 0x3f - base;
    const int scaled = total == 0 ? 0 : span * static_cast<int>(cur) / static_cast<int>(total);
    return static_cast<std::uint8_t>(scaled + base);
}

} // namespace poolup::game::intro
