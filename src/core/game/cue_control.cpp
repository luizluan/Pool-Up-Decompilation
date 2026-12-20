// Port of the cue widget shot control (vtable 0x4520ac). See cue_control.h.
//
// x87 runs with 53-bit precision (control word 0x27f), so intermediate
// values are computed in double and rounded to float where the original
// stores a DWORD.

#include <poolup/game/cue_control.h>

#include <cmath>

namespace poolup::game {

namespace {

// __ftol (0x435b60): truncation toward zero.
int ftol(double v) noexcept { return static_cast<int>(v); }

// Table limits (0x40b630): 0x46a748 = 0x53, 0x46a750 = 0x231.
constexpr int kTableLeft = 0x53;
constexpr int kTableRight = 0x231;
// Ball radius 7.5f (0x452044) and the head string x 445.0f (0x452048).
constexpr double kHandRadius = 7.5;
constexpr double kHeadX = 445.0;

// 0x40b6c0: the area behind the head string (0x46a730..0x46a73c).
constexpr int kHandLeft = static_cast<int>(kHeadX);                  // 445
constexpr int kHandTop = static_cast<int>(kHandRadius + 55.0);      // 0x4515c8
constexpr int kHandRight = static_cast<int>(560.0 - kHandRadius);   // 0x4515c4
constexpr int kHandBottom = static_cast<int>(286.0 - kHandRadius);  // 0x4515c0

}  // namespace

void CueControl::clamp_hand(int placement, int& x, int& y) noexcept {
    // The cursor is kept in 16-bit words.
    auto cx = static_cast<std::int16_t>(x);
    auto cy = static_cast<std::int16_t>(y);
    if (placement == 1) {
        // 0x40bef3: integer limits.
        if (cx < kHandLeft) cx = static_cast<std::int16_t>(kHandLeft);
        if (cx > kHandRight) cx = static_cast<std::int16_t>(kHandRight);
    } else if (placement == 0) {
        // 0x40bf2d: float comparisons against the cushions minus a radius.
        const double low = static_cast<double>(kTableLeft) + kHandRadius;
        if (static_cast<double>(cx) < low) {
            cx = static_cast<std::int16_t>(ftol(low));
        }
        const double high = static_cast<double>(kTableRight) - kHandRadius;
        if (!(static_cast<double>(cx) <= high)) {
            cx = static_cast<std::int16_t>(ftol(high));
        }
    } else if (placement == 2) {
        // 0x40bf97: fixed column.
        cx = static_cast<std::int16_t>(ftol(kHeadX));
    }
    // 0x40bfb5: y for every placement.
    if (cy < kHandTop) cy = static_cast<std::int16_t>(kHandTop);
    if (cy > kHandBottom) cy = static_cast<std::int16_t>(kHandBottom);
    x = cx;
    y = cy;
}

float CueControl::aim_angle(float ball_x, float ball_y, int mouse_x,
                            int mouse_y) noexcept {
    // 0x40bc79: offsets are 16-bit differences against ftol(pos + 0.5).
    const auto dx = static_cast<std::int16_t>(
        mouse_x - ftol(static_cast<double>(ball_x) + 0.5));
    const auto dy = static_cast<std::int16_t>(
        mouse_y - ftol(static_cast<double>(ball_y) + 0.5));
    if (dy == 0) {
        // 0x40bcac: cursor level with the ball.
        return dx >= 0 ? static_cast<float>(kPi) : 0.0f;
    }
    // fild dx; fidiv -dy; fld1; fpatan → atan(dx / -dy).
    const double q = static_cast<double>(dx) / static_cast<double>(-dy);
    // dy > 0 adds pi·1.5 (0x4521b0), otherwise pi·0.5 (0x4515b8).
    const double base = kPi * (dy > 0 ? 1.5 : 0.5);
    return static_cast<float>(std::atan(q) + base);
}

float CueControl::charge_length(std::uint32_t held_ms) noexcept {
    // (now - t0) × 63 as int32 (shl 6; sub), fild, × 0.001f, + 12.0f.
    const auto scaled = static_cast<std::int32_t>(held_ms * 63u);
    const double v = static_cast<double>(scaled) * static_cast<double>(kChargeRate) +
                     static_cast<double>(kRestLength);
    if (v >= static_cast<double>(kMaxLength)) {
        return kMaxLength;
    }
    return static_cast<float>(v);
}

float CueControl::stroke_length(float pull, std::uint32_t elapsed_ms) noexcept {
    // fild t; fmul pull; fmul 0.01f; fsubr pull; fst float.
    const double t = static_cast<double>(static_cast<std::int32_t>(elapsed_ms));
    const double v = t * static_cast<double>(pull) * static_cast<double>(kStrokeRate);
    return static_cast<float>(static_cast<double>(pull) - v);
}

float CueControl::shot_force(float pull) noexcept {
    return static_cast<float>(
        (static_cast<double>(pull) - static_cast<double>(kRestLength)) *
        static_cast<double>(kForceScale));
}

CueEvents CueControl::begin_aim(const physics::Ball* cue_ball, int mouse_x,
                                int mouse_y, std::uint32_t now_ms) {
    state_ = CueState::Aim;
    return update(cue_ball, mouse_x, mouse_y, now_ms, true);
}

void CueControl::mouse_down(std::uint32_t now_ms) noexcept {
    // 0x40ba61: the widget captures the mouse; only state 5 reacts.
    if (state_ != CueState::Aim) {
        return;
    }
    state_ = CueState::Charge;
    t0_ = now_ms;
    fired_ = false;
}

CueEvents CueControl::mouse_up(int x, int y, std::uint32_t now_ms) {
    CueEvents events;
    // 0x40babe: the release point must hit the widget (0x4053a0).
    if (!rect_.contains(x, y)) {
        return events;
    }
    if (state_ == CueState::BallInHand) {
        // 0x40bb4d: the table checks the placement (0x40f030) and sends 0x42.
        events.hand_release = true;
        return events;
    }
    if (state_ != CueState::Charge) {
        return events;
    }
    state_ = CueState::Stroke;
    view_.length = charge_length(now_ms - t0_);
    pull_ = view_.length;
    t0_ = now_ms;
    events.moved = true;
    return events;
}

CueEvents CueControl::update(const physics::Ball* cue_ball, int mouse_x,
                             int mouse_y, std::uint32_t now_ms, bool force) {
    CueEvents events;
    switch (state_) {
        case CueState::Aim: {  // 0x40bc10
            if (!hover_ && !force) {
                break;
            }
            if (cue_ball == nullptr) {
                break;
            }
            view_.x = cue_ball->position.x;
            view_.y = cue_ball->position.y;
            view_.length = kRestLength;
            view_.angle = aim_angle(view_.x, view_.y, mouse_x, mouse_y);
            events.moved = true;
            break;
        }
        case CueState::Charge: {  // 0x40bd58
            if (!hover_) {
                // Cursor left the table: back to aiming at rest length.
                view_.length = kRestLength;
                state_ = CueState::Aim;
            } else {
                view_.length = charge_length(now_ms - t0_);
            }
            events.moved = true;
            break;
        }
        case CueState::Stroke: {  // 0x40bdd0
            // fst keeps the unrounded value on the stack for the > 0 test
            // (0x40bdf9); the 7.5 test reloads the stored float (0x40be43).
            const double t =
                static_cast<double>(static_cast<std::int32_t>(now_ms - t0_));
            const double exact =
                static_cast<double>(pull_) -
                t * static_cast<double>(pull_) * static_cast<double>(kStrokeRate);
            const float length = static_cast<float>(exact);
            if (exact > 0.0) {
                view_.length = length;
                events.moved = true;
            } else {
                view_.length = 0.0f;
                state_ = CueState::Idle;  // vtable +0xe4
                events.stroke_done = true;
            }
            if (length <= kShotLength && !fired_) {
                ++shots_;
                view_.force = shot_force(pull_);
                events.shot = true;
                fired_ = true;
            }
            break;
        }
        case CueState::BallInHand: {  // 0x40beab
            if (!hover_ && !force) {
                break;
            }
            // 0x40bec2 sets cursor 0x69; 0x4256f0 reads the cursor.
            int x = mouse_x;
            int y = mouse_y;
            clamp_hand(placement_, x, y);
            events.hand_moved = true;
            events.hand_x = x;
            events.hand_y = y;
            break;
        }
        default:
            // State 3 (0x40c038, joker pick) is not ported yet.
            break;
    }
    return events;
}

} // namespace poolup::game
