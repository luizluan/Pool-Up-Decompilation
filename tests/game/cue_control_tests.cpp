// Cue shot control tests: the cue widget of vtable 0x4520ac â€” update
// FUN_0040bbf0, mouse down 0x40ba50, mouse up 0x40baa0, hover 0x42fc60 and
// begin aiming 0x40b9a0. Expected values come from the recovered formulas.

#include <poolup/game/cue_control.h>
#include <poolup/game/physics.h>

#include <cmath>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << "\n";
    if (!condition) {
        ++failures;
    }
}

using namespace poolup::game;

constexpr double kPi = 3.14159265;

physics::Ball ball_at(float x, float y) {
    physics::Ball b{};
    b.position = {x, y};
    return b;
}

}  // namespace

int main() {
    // --- Aim angle (0x40bc79..0x40bd46) -------------------------------------
    {
        // Ball at (100.4, 200.6): ftol(+0.5) gives (100, 201).
        check(CueControl::aim_angle(100.4f, 200.6f, 150, 201) ==
                  static_cast<float>(kPi),
              "cursor level and right of the ball: angle pi");
        check(CueControl::aim_angle(100.4f, 200.6f, 100, 201) ==
                  static_cast<float>(kPi),
              "cursor on the ball: dx 0 counts as right (pi)");
        check(CueControl::aim_angle(100.4f, 200.6f, 50, 201) == 0.0f,
              "cursor level and left: angle 0");
        check(CueControl::aim_angle(100.4f, 200.6f, 100, 150) ==
                  static_cast<float>(kPi * 0.5),
              "cursor straight above: pi/2");
        check(CueControl::aim_angle(100.4f, 200.6f, 100, 250) ==
                  static_cast<float>(kPi * 1.5),
              "cursor straight below: 1.5 pi");
        // Above and right by 30/40: atan(30/40) + pi/2.
        check(CueControl::aim_angle(100.4f, 200.6f, 130, 161) ==
                  static_cast<float>(std::atan(30.0 / 40.0) + kPi * 0.5),
              "above-right: atan(dx / -dy) + pi/2");
        // Below and right by 30/40: atan(30 / -40) + 1.5 pi.
        check(CueControl::aim_angle(100.4f, 200.6f, 130, 241) ==
                  static_cast<float>(std::atan(-30.0 / 40.0) + kPi * 1.5),
              "below-right: atan(dx / -dy) + 1.5 pi");
        // The shot handler 0x403f75 moves the ball along (-cos, -sin):
        // toward the cursor.
        const float a = CueControl::aim_angle(0.0f, 0.0f, 30, -40);
        check(-std::cos(a) > 0.0f && -std::sin(a) < 0.0f,
              "shot direction points at the cursor");
    }

    // --- Charge length (0x40bd74, 0x40bae5) ---------------------------------
    {
        check(CueControl::charge_length(0) == 12.0f, "charge starts at 12");
        check(CueControl::charge_length(1000) ==
                  static_cast<float>(63000.0 * static_cast<double>(0.001f) + 12.0),
              "1 s held: 63000 Ã— 0.001f + 12");
        // 75 is reached after (75 - 12) / 0.063 = 1000 ms.
        check(CueControl::charge_length(1001) == 75.0f,
              "charge clamps at 75");
        check(CueControl::charge_length(5000) == 75.0f,
              "long hold stays at 75");
    }

    // --- Stroke and force (0x40bdd0, 0x40be66) ------------------------------
    {
        check(CueControl::stroke_length(75.0f, 0) == 75.0f,
              "stroke starts at the pull length");
        // L = P - tÂ·PÂ·0.01f: with P = 75, L reaches 7.5 at t â‰ˆ 90 ms.
        check(CueControl::stroke_length(75.0f, 50) ==
                  static_cast<float>(75.0 - 50.0 * 75.0 * static_cast<double>(0.01f)),
              "stroke length after 50 ms");
        check(CueControl::shot_force(75.0f) == 882.0f, "full pull force 882");
        check(CueControl::shot_force(12.0f) == 0.0f, "rest pull force 0");
    }

    // --- State machine ------------------------------------------------------
    {
        CueControl cue;
        cue.set_rect({0, 0, 639, 479});
        const physics::Ball white = ball_at(100.0f, 200.0f);

        check(cue.state() == CueState::Idle, "new cue is idle");
        auto ev = cue.begin_aim(&white, 150, 200, 1000);
        check(cue.state() == CueState::Aim && ev.moved,
              "begin_aim: state 5 and a forced update");
        check(cue.view().length == 12.0f && cue.view().x == 100.0f &&
                  cue.view().angle == static_cast<float>(kPi),
              "aim view: rest length, ball position, angle");

        // Without hover the per-frame update does not follow the cursor.
        ev = cue.update(&white, 100, 150, 1010, false);
        check(!ev.moved && cue.view().angle == static_cast<float>(kPi),
              "state 5 ignores the cursor while not hovering");
        cue.mouse_move(100, 150);
        ev = cue.update(&white, 100, 150, 1020, false);
        check(ev.moved && cue.view().angle == static_cast<float>(kPi * 0.5),
              "state 5 follows the cursor while hovering");

        cue.mouse_down(2000);
        check(cue.state() == CueState::Charge, "mouse down: state 6");
        ev = cue.update(&white, 100, 150, 2500, false);
        check(ev.moved &&
                  cue.view().length == CueControl::charge_length(500),
              "state 6 pulls the cue back with time");

        // Leaving the widget cancels the charge.
        cue.mouse_move(700, 150);
        ev = cue.update(&white, 700, 150, 2600, false);
        check(cue.state() == CueState::Aim && cue.view().length == 12.0f,
              "leaving the table cancels the charge");

        // Charge again and release inside.
        cue.mouse_move(100, 150);
        cue.mouse_down(3000);
        ev = cue.mouse_up(700, 150, 3400);
        check(cue.state() == CueState::Charge && !ev.moved,
              "release outside the widget does nothing");
        ev = cue.mouse_up(100, 150, 4000);
        check(cue.state() == CueState::Stroke && ev.moved &&
                  cue.view().length == 75.0f,
              "release inside: state 7 with the pull length");

        ev = cue.update(&white, 100, 150, 4050, false);
        check(ev.moved && !ev.shot && cue.state() == CueState::Stroke,
              "stroke moves the cue forward");
        // 7.5 is reached at t = 90 ms (75 - 90Â·0.75 = 7.5).
        ev = cue.update(&white, 100, 150, 4091, false);
        check(ev.shot && cue.view().force == 882.0f && cue.shot_count() == 1,
              "shot fires when the tip reaches 7.5");
        ev = cue.update(&white, 100, 150, 4095, false);
        check(!ev.shot, "the shot fires once");
        ev = cue.update(&white, 100, 150, 4100, false);
        check(!ev.stroke_done, "length stays positive before the end");
        ev = cue.update(&white, 100, 150, 4101, false);
        check(ev.stroke_done && cue.state() == CueState::Idle &&
                  cue.view().length == 0.0f,
              "stroke ends at length 0 and the cue goes idle");

        cue.mouse_down(5000);
        check(cue.state() == CueState::Idle,
              "mouse down outside state 5 is ignored");
    }

    // A weak pull fires on the first stroke frame, together with the end.
    {
        CueControl cue;
        cue.set_rect({0, 0, 639, 479});
        const physics::Ball white = ball_at(100.0f, 200.0f);
        cue.begin_aim(&white, 150, 200, 0);
        cue.mouse_move(150, 200);
        cue.mouse_down(100);
        cue.mouse_up(150, 200, 100);
        auto ev = cue.update(&white, 150, 200, 300, false);
        check(ev.stroke_done && ev.shot && cue.view().force == 0.0f,
              "zero hold: stroke ends and fires with force 0 in one frame");
    }

    // --- Ball in hand, state 1 (0x40b980, 0x40beab, 0x40bb4d) ---------------
    {
        // Placement 1 (0x404aa9, new rack): x in [0x46a730, 0x46a738] =
        // [445, 552], y in [0x46a734, 0x46a73c] = [62, 278] (0x40b6c0).
        int x = 0, y = 0;
        CueControl::clamp_hand(1, x, y);
        check(x == 445 && y == 62, "placement 1 clamps to the top-left (445, 62)");
        x = 600; y = 300;
        CueControl::clamp_hand(1, x, y);
        check(x == 552 && y == 278, "placement 1 clamps to the bottom-right (552, 278)");
        x = 500; y = 100;
        CueControl::clamp_hand(1, x, y);
        check(x == 500 && y == 100, "placement 1 keeps an inside point");

        // Placement 0 (scratch): x in [ftol(83 + 7.5), ftol(561 - 7.5)].
        x = 50; y = 100;
        CueControl::clamp_hand(0, x, y);
        check(x == 90, "placement 0: x below 90.5 becomes ftol(90.5) = 90");
        x = 91;
        CueControl::clamp_hand(0, x, y);
        check(x == 91, "placement 0: x 91 stays");
        x = 553;
        CueControl::clamp_hand(0, x, y);
        check(x == 553, "placement 0: x 553 is not above 553.5");
        x = 554; y = 10;
        CueControl::clamp_hand(0, x, y);
        check(x == 553 && y == 62, "placement 0: x 554 becomes 553, y clamps to 62");

        // Placement 2 (solo and diamond scratch): x = ftol(445.0f).
        x = 100; y = 400;
        CueControl::clamp_hand(2, x, y);
        check(x == 445 && y == 278, "placement 2 fixes x at 445");

        CueControl cue;
        cue.set_rect({0, 0, 639, 479});
        cue.begin_ball_in_hand(1);
        check(cue.state() == CueState::BallInHand && cue.placement() == 1,
              "0x40b980 sets state 1 and +0xd0");
        auto ev = cue.update(nullptr, 300, 100, 0, false);
        check(!ev.hand_moved, "state 1 without hover or force does nothing");
        cue.mouse_move(300, 100);
        ev = cue.update(nullptr, 300, 100, 0, false);
        check(ev.hand_moved && ev.hand_x == 445 && ev.hand_y == 100,
              "state 1 with hover moves the ball to the clamped cursor (0x34)");
        cue.mouse_down(10);
        check(cue.state() == CueState::BallInHand, "mouse down keeps state 1");
        ev = cue.mouse_up(300, 100, 20);
        check(ev.hand_release && cue.state() == CueState::BallInHand,
              "mouse up in state 1 asks for the 0x40f030 check");
        ev = cue.mouse_up(700, 100, 20);
        check(!ev.hand_release, "mouse up outside the widget is ignored");
    }

    if (failures == 0) {
        std::cout << "All cue control tests passed.\n";
        return 0;
    }
    std::cout << failures << " cue control test(s) failed.\n";
    return 1;
}
