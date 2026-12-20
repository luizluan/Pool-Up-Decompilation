#ifndef POOLUP_GAME_CUE_CONTROL_H
#define POOLUP_GAME_CUE_CONTROL_H

// ============================================================================
// Shot control of the cue object — port of the cue widget class
// (constructor FUN_0040b730, vtable 0x4520ac). The table creates one per
// player (0x403d9d with id 0x301d, 0x403e00 with id 0x301e) as a child at
// (0, 0) with the size of its parent.
//
// Recovered vtable slots:
//   +0x84 0x40ba50 mouse down      +0x88 0x40baa0 mouse up
//   +0x8c 0x42fc60 mouse move (hover flag +0x6d, events 0xf / 0x10)
//   +0x9c 0x40bbf0 per-frame update, state machine on +0x8c
//   +0xd0 0x40b960 get state       +0xd4 0x40b970 set state
//   +0xe0 0x40b9a0 begin aiming: state 5, then update(force = 1)
//   +0xe4 0x40b9c0 state 0
// Time comes from 0x425680 = GetTickCount. The cursor is read with
// GetCursorPos + ScreenToClient (0x4256f0).
//
// The view block at +0x70 is the payload of events 0x33 (cue moved) and
// 0x2f (shot, read by 0x403f75 as angle +0xc and force +0x10).
// ============================================================================

#include <poolup/game/physics.h>

#include <cstdint>

namespace poolup::game {

enum class CueState : int {
    Idle = 0,        // 0x40b9c0
    BallInHand = 1,  // 0x40b980 (vtable +0xdc), update 0x40beab
    Aim = 5,         // 0x40bc10
    Charge = 6,      // 0x40bd58
    Stroke = 7,      // 0x40bdd0
};

// Cue object +0x70..+0x80.
struct CueView {
    float x = 0.0f;       // +0x70 cue ball x
    float y = 0.0f;       // +0x74 cue ball y
    float length = 0.0f;  // +0x78 distance of the cue tip from the ball
    float angle = 0.0f;   // +0x7c radians, shot direction (-cos, -sin)
    float force = 0.0f;   // +0x80 shot force (0x2f payload)
};

// Inclusive client rectangle of the widget (hit test 0x4053a0).
struct CueRect {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
    [[nodiscard]] bool contains(int x, int y) const noexcept {
        return x >= left && x <= right && y >= top && y <= bottom;
    }
};

// Events sent through the sink at +0x4c during one call.
struct CueEvents {
    bool moved = false;        // 0x33
    bool stroke_done = false;  // 0x30
    bool shot = false;         // 0x2f
    // State 1: the caller moves simulator ball 0 (ball vtable +0x10 =
    // 0x40d7c0) to (hand_x, hand_y) and sends 0x34 (0x40c010..0x40c02b).
    bool hand_moved = false;
    int hand_x = 0;
    int hand_y = 0;
    // State 1 mouse up: the caller runs 0x40f030(0) and, when it passes,
    // sends 0x42 (0x40bb5a..0x40bb7b).
    bool hand_release = false;
};

class CueControl {
public:
    // Constants of 0x40bbf0 / 0x40baa0.
    static constexpr float kRestLength = 12.0f;       // 0x4521a4
    static constexpr float kMaxLength = 75.0f;        // 0x4521a0
    static constexpr float kChargeRate = 0.001f;      // 0x451a34, × 63 per ms
    static constexpr float kStrokeRate = 0.01f;       // 0x4521ac
    static constexpr float kShotLength = 7.5f;        // 0x452044
    static constexpr float kForceScale = 14.0f;       // 0x4521a8
    static constexpr double kPi = 3.14159265;         // 0x452050

    void set_rect(const CueRect& rect) noexcept { rect_ = rect; }
    [[nodiscard]] const CueRect& rect() const noexcept { return rect_; }

    [[nodiscard]] CueState state() const noexcept { return state_; }
    [[nodiscard]] const CueView& view() const noexcept { return view_; }
    [[nodiscard]] bool hovering() const noexcept { return hover_; }
    // +0xb0, incremented by every shot.
    [[nodiscard]] int shot_count() const noexcept { return shots_; }

    // 0x40b9c0 (vtable +0xe4).
    void set_idle() noexcept { state_ = CueState::Idle; }

    // 0x40b980 (vtable +0xdc): state 1 and +0xd0 = placement. Placement 0
    // is the whole table, 1 the area behind the head string, 2 the fixed
    // column x = 445.
    void begin_ball_in_hand(int placement) noexcept {
        state_ = CueState::BallInHand;
        placement_ = placement;
    }
    [[nodiscard]] int placement() const noexcept { return placement_; }

    // 0x40bef3..0x40bfe4: clamps the cursor for ball in hand. The limits
    // are the globals set by 0x40b630 and 0x40b6c0.
    static void clamp_hand(int placement, int& x, int& y) noexcept;

    // 0x40b9a0 (vtable +0xe0): state 5 and a forced update.
    CueEvents begin_aim(const physics::Ball* cue_ball, int mouse_x, int mouse_y,
                        std::uint32_t now_ms);

    // 0x42fc60 (vtable +0x8c): hover flag +0x6d.
    void mouse_move(int x, int y) noexcept { hover_ = rect_.contains(x, y); }

    // 0x40ba50 (vtable +0x84).
    void mouse_down(std::uint32_t now_ms) noexcept;

    // 0x40baa0 (vtable +0x88).
    CueEvents mouse_up(int x, int y, std::uint32_t now_ms);

    // 0x40bbf0 (vtable +0x9c). `force` is the byte argument: 1 from
    // 0x40b9a0, 0 from the per-frame call at 0x40424d.
    CueEvents update(const physics::Ball* cue_ball, int mouse_x, int mouse_y,
                     std::uint32_t now_ms, bool force);

    // Pure formulas, exposed for tests.
    // State 5 angle from the cursor offset (0x40bc79..0x40bd46).
    [[nodiscard]] static float aim_angle(float ball_x, float ball_y, int mouse_x,
                                         int mouse_y) noexcept;
    // State 6 / mouse-up pull length after `held_ms` (0x40bd74, 0x40bae5).
    [[nodiscard]] static float charge_length(std::uint32_t held_ms) noexcept;
    // State 7 length after `elapsed_ms` from release with pull `pull`
    // (0x40bdd0..0x40bdf5).
    [[nodiscard]] static float stroke_length(float pull,
                                             std::uint32_t elapsed_ms) noexcept;
    // 0x40be66: force = (pull - 12) × 14.
    [[nodiscard]] static float shot_force(float pull) noexcept;

private:
    CueRect rect_{};
    CueState state_ = CueState::Idle;  // +0x8c
    CueView view_{};                   // +0x70
    std::uint32_t t0_ = 0xffffffffu;   // +0x90
    float pull_ = -1.0f;               // +0x98
    bool fired_ = false;               // +0x9c
    bool hover_ = false;               // +0x6d
    int shots_ = 0;                    // +0xb0
    int placement_ = 0;                // +0xd0
};

} // namespace poolup::game

#endif // POOLUP_GAME_CUE_CONTROL_H
