// Game panel tests: score of the player object (0x40b870, 0x40b8e0,
// 0x40b930), foul penalties of FUN_00404ac0 / FUN_00405190, the number
// widget (0x4171e0, 0x417230, 0x417360, 0x416db0, 0x417070) and the panel
// refresh and messages of the game screen (0x4094b0, 0x4099d0, 0x409bd0).
//
// Expected values follow the recovered instructions cited in each check.

#include <poolup/game/game_panel.h>
#include <poolup/game/physics.h>
#include <poolup/game/rules.h>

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
using namespace poolup::game::panel;
using poolup::game::physics::Ball;
using poolup::game::physics::BallState;
using poolup::game::physics::Random;
using poolup::game::physics::Simulator;
using poolup::game::Vec2;
using rules::Group;
using rules::kFoulPenalty;
using rules::Match;
using rules::MatchMode;

Ball* setup_ball(Simulator& sim, int number, float x, float y) {
    for (int n = 0; n < 16; ++n) {
        Ball* ball = sim.ball_by_number(n);
        ball->position = Vec2{-500.0f, -500.0f};
        ball->previous = ball->position;
        ball->velocity = Vec2{};
        ball->force = Vec2{};
        ball->state = static_cast<int>(BallState::Stopped);
    }
    Ball* ball = sim.ball_by_number(number);
    ball->position = Vec2{x, y};
    ball->previous = ball->position;
    ball->state = static_cast<int>(BallState::Rolling);
    return ball;
}

} // namespace

int main() {
    // --- Player score (0x40b8e0, 0x40b870, 0x40b930) --------------------
    {
        rules::PlayerPanel p;
        check(p.points(true) == 0, "no shots: accuracy 0, points 0 (0x40b91e)");
        p.shots = 4;
        p.score = 3;
        check(p.points(true) == 7500, "3 of 4: 0.75 * 10000 (0x45204c)");
        p.score = 9;
        check(p.points(true) == 10000, "accuracy capped at 1.0 (0x4515b0)");
        p.add_penalty(kFoulPenalty);
        check(p.penalty == 250.0f, "foul adds 0xfa to +0xcc (0x40b930)");
        check(p.points(false) == 9750, "points = +0xc8 - +0xcc");
        p.add_penalty(20000);
        check(p.points(true) == 0, "negative points clamp to 0 (0x40b89c)");
        p.shots = 3;
        p.score = 1;
        p.penalty = 0.0f;
        check(p.points(true) == 3333, "1/3: ftol truncates 3333.33");
    }

    // --- Fouls take 250 points (vtable+0xc8(0xfa) call sites) -----------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(4);
        match.new_rack(rng);
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(1).group = static_cast<int>(Group::Stripes);
        (void)match.shoot(0.0f, 100.0f);
        Ball* twelve = setup_ball(sim, 12, 200.0f, 170.5f);
        twelve->pocket = 3;
        (void)match.on_pocket(12);
        check(match.panel(0).penalty == 250.0f && match.panel(1).penalty == 0.0f,
              "mode 0 opponent ball: shooter pays 250 (0x404d85)");
    }
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(5);
        match.new_rack(rng);
        (void)match.shoot(0.0f, 100.0f);
        // Nothing hit and nothing potted: end of shot in phase 0.
        match.on_shot_ended();
        check(match.panel(0).penalty == 250.0f,
              "mode 0 shot ending in phase 0 pays 250 (0x4045ef)");
    }
    {
        Simulator sim(0);
        Match match(MatchMode::Solo, &sim);
        Random rng(6);
        match.new_rack(rng);
        (void)match.shoot(0.0f, 100.0f);
        Ball* cue = setup_ball(sim, 0, 200.0f, 170.5f);
        cue->pocket = 2;
        (void)match.on_pocket(0);
        check(match.panel(0).penalty == 250.0f,
              "solo cue ball potted pays 250 (0x404ba5)");
    }

    // --- Counting step (0x417230) ----------------------------------------
    check(counter_step(0) == 0, "step of 0 is 0");
    check(counter_step(7) == 1, "step of 7 is 1");
    check(counter_step(1234) == 1111, "one unit per decimal place");
    check(counter_step(10000) == 10000, "exact power of ten");
    check(counter_step(-205) == -101, "sign follows the difference");
    check(counter_step(25000000) == 11000000, "10^7 and every lower place count once");

    // --- Number widget (0x4171e0, 0x417360, 0x416db0) ---------------------
    {
        NumberWidget w(100, 50, 10, 5, 0x32, 1000);
        check(w.set_value(250, false), "new target accepted");
        check(!w.set_value(250, false), "same target returns false");
        check(w.shown() == 0, "animated widget keeps the shown value");
        w.tick(1049);
        check(w.shown() == 0, "no step before the 0x32 ms interval");
        w.tick(1050);
        check(w.shown() == 110, "first step 0 -> 110 (250: hundreds and tens)");
        w.tick(1100);
        check(w.shown() == 220, "second step adds 110");
        w.tick(1150);
        check(w.shown() == 230, "third step adds 10");
        w.tick(1200);
        check(w.shown() == 240, "fourth step adds 10");
        w.tick(1250);
        check(w.shown() == 250, "fifth step reaches the target");
        (void)w.set_value(-5, true);
        check(w.target() == 0 && w.shown() == 0, "negatives clamp to 0, immediate");

        NumberWidget d(10, 20, 8, 2, 0x32, 0);
        (void)d.set_value(7, true);
        const auto ones = d.digit(1);
        const auto tens = d.digit(0);
        check(ones.value == 7 && tens.value == 0, "leading zero is drawn");
        check(tens.x == 10 && ones.x == 24, "14-pixel cells from the left");
        check(ones.y_offset == 7 && tens.y_offset == 0,
              "changed digit bounces from table index 1 (+7)");
        d.tick(0x32);
        check(d.digit(1).y_offset == -4, "bounce advances on each render");
        d.tick(0x64);
        d.tick(0x96);
        d.tick(0xc8);
        check(d.digit(1).y_offset == 0, "bounce table ends at 0 (index 5)");
        d.tick(0xfa);
        check(d.digit(1).y_offset == 0, "bounce stops after wrapping to 0");
    }

    // --- Message priority (0x409bd0) --------------------------------------
    {
        GamePanel panel(0);
        check(panel.message() == kFirstMessage, "first message 0x1396");
        panel.show_message(kMessageFoul, 2, 100);
        check(panel.message() == kMessageFoul, "priority 2 replaces -1");
        panel.show_message(kMessageBallPocketed, 1, 200);
        check(panel.message() == kMessageFoul, "lower priority is ignored");
        panel.show_message(kMessageBallPocketed, 1, 4101);
        check(panel.message() == kMessageBallPocketed,
              "any message after 4000 ms");
        panel.show_message(kMessageCueBall, 1, 4102);
        check(panel.message() == kMessageCueBall, "equal priority replaces");
    }

    // --- Panel refresh and pocketed balls (0x4094b0, 0x4099d0) -----------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(7);
        match.new_rack(rng);
        GamePanel panel(0);
        match.panel(1).group = static_cast<int>(Group::Solids);
        match.panel(1).score = 2;
        match.panel(1).shots = 4;
        panel.on_event(match, static_cast<int>(rules::UiEvent::PlayerChanged), 1,
                       true, 10);
        check(panel.name() == 0x13bb, "player 2 name bitmap 5051");
        check(panel.numbers()[0].x() == 0xdb && panel.numbers()[1].x() == 0x121 &&
                  panel.numbers()[2].x() == 0xe1,
              "numbers move to the player-2 columns");
        check(panel.numbers()[2].shown() == 5000,
              "event 0x43 shows the points at once");
        check(panel.numbers()[0].target() == 2 && panel.numbers()[1].target() == 4,
              "score and shot counters get their targets");
        check(panel.group_icon() && panel.group_icon()->bitmap == kGroupSolids &&
                  panel.group_icon()->x == 0x181,
              "group 2 icon 0xd1b at the player-2 column");

        panel.show_pocketed(match, 3, false, true, 5000);
        panel.show_pocketed(match, 11, true, true, 5001);
        check(panel.message() == kMessageFoul, "opponent ball shows 0x13a2");
        check(panel.pocket_row()[0] && panel.pocket_row()[0]->bitmap == 0xd16 + 11 &&
                  panel.pocket_row()[0]->x == kPocketRowX,
              "newest ball at (0x255, 0x1bb)");
        check(panel.pocket_row()[1] && panel.pocket_row()[1]->bitmap == 0xd16 + 3 &&
                  panel.pocket_row()[1]->x == kPocketRowX - 25,
              "older balls shift 25 px left");
        for (int n = 0; n < 5; ++n) {
            panel.show_pocketed(match, 8, false, true, 9000 + n);
        }
        check(panel.message() == kMessageEightBall, "8 ball shows 0x1393");
        check(panel.pocket_row()[4] && panel.pocket_row()[4]->bitmap == 0xd16 + 8,
              "row keeps five balls (0x30e5..0x30e9)");
    }

    // --- Bonus offer dialog, joker buttons and drag (0x40879a, 0x4090ba,
    //     0x408e72, 0x408ebe, 0x408d47) ---------------------------------------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(12);
        match.new_rack(rng);
        GamePanel panel(0);
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(1).group = static_cast<int>(Group::Stripes);
        match.panel(0).held_bonus[1] = true;
        match.set_ui_handler([&](int id, int arg) {
            panel.on_event(match, id, arg, true, 100);
        });
        panel.refresh(match, true, true, true, true, -1, false, 0);
        check(panel.click_targets().empty(),
              "no buttons outside the offer: static joker bitmaps (0x41af70)");

        match.begin_bonus_choice();
        check(panel.offer_open(), "event 0x4d opens the dialog");
        auto targets = panel.click_targets();
        check(targets.size() == 2 && targets[0].id == kOfferAcceptId &&
                  targets[0].art.x == 0x147 && targets[0].art.y == 0x171 &&
                  targets[0].art.layer == 0x16 && targets[0].art.bitmap == 0xe1a,
              "accept button 0x30fb: bitmap 0xe1a at (0x147, 0x171), layer 0x16");
        check(targets[1].id == kOfferDeclineId && targets[1].art.x == 0x105 &&
                  targets[1].art.bitmap == 0xe24 && targets[1].art.layer == 0x17,
              "decline button 0x30fc: bitmap 0xe24 at (0x105, 0x171), layer 0x17");
        bool dialog_drawn = false;
        for (const PlacedBitmap& b : panel.bitmaps()) {
            dialog_drawn = dialog_drawn || (b.bitmap == 0xe10 && b.x == 0xe5 &&
                                            b.y == 0x122 && b.layer == 0x15);
        }
        check(dialog_drawn, "dialog bitmap 0xe10 at (0xe5, 0x122), layer 0x15");

        panel.press(kOfferAcceptId, 0, 0, match);
        check(panel.click_targets()[0].art.bitmap == 0xe1c, "pressed art 0xe1c");
        // Released away from the button: no event 0x15.
        panel.release(kOfferAcceptId, false, match, 200);
        check(panel.offer_open() && match.bonus_choice_state() == 2,
              "a release outside the button changes nothing");
        panel.press(kOfferAcceptId, 0, 0, match);
        panel.release(kOfferAcceptId, true, match, 300);
        check(!panel.offer_open(), "event 0x15 hides 0x30fa..0x30fc");
        check(match.bonus_choice_state() == 4, "0x30fb: state 2 -> 4");
        check(panel.message() == kMessageChooseBonus, "message 0x139b");
        targets = panel.click_targets();
        check(targets.size() == 1 && targets[0].id == kJokerFirstId + 1 &&
                  targets[0].draggable && targets[0].art.bitmap == 3510 &&
                  targets[0].art.layer == 0x11,
              "state 4: the held joker is a draggable button (0x42b570)");

        const int home_x = targets[0].art.x;
        const int home_y = targets[0].art.y;
        panel.press(kJokerFirstId + 1, home_x + 3, home_y + 4, match);
        check(match.bonus_choice_state() == 3 && match.pending_bonus_type() == 1,
              "event 0xc: type 1 chosen (state 3)");
        check(panel.dragging() && panel.click_targets()[0].art.bitmap == 3511,
              "pressed art 3511 while dragged");
        check(panel.drag_to(home_x + 53, home_y + 24),
              "the drag follows the cursor");
        check(panel.click_targets()[0].art.x == home_x + 50 &&
                  panel.click_targets()[0].art.y == home_y + 20,
              "the grab offset is kept");

        match.hover_bonus_ball(9, static_cast<int>(Group::Stripes));
        check(panel.hover_marker() && panel.hover_marker()->bitmap == 0xd16 + 9 &&
                  panel.hover_marker()->x == home_x + 7 &&
                  panel.hover_marker()->y == home_y + 9 &&
                  panel.hover_marker()->layer == 0xe,
              "event 0x46: marker 0x30fe, ball icon 0xd16 + 9 at slot + (7, 9)");
        match.hover_bonus_ball(-1, 0);
        check(!panel.hover_marker(), "event 0x46 with no ball hides 0x30fe");

        match.hover_bonus_ball(9, static_cast<int>(Group::Stripes));
        panel.release(kJokerFirstId + 1, false, match, 400);
        check(!panel.dragging(), "event 0xe ends the drag");
        check(match.bonus_pockets()[1].ball == 9 && !match.panel(0).held_bonus[1],
              "the drop assigns the hovered ball");
        check(!panel.hover_marker(), "the refresh after 0x3b hides the marker");
        check(panel.click_targets().empty(), "no joker buttons are left");
    }
    // Declining ends the offer with event 0x3c.
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(12);
        match.new_rack(rng);
        GamePanel panel(0);
        match.panel(0).held_bonus[0] = true;
        match.set_ui_handler([&](int id, int arg) {
            panel.on_event(match, id, arg, true, 100);
        });
        match.begin_bonus_choice();
        panel.press(kOfferDeclineId, 0, 0, match);
        panel.release(kOfferDeclineId, true, match, 10);
        check(!panel.offer_open(), "decline hides the dialog");
        check(match.panel(0).held_bonus[0], "declining keeps the bonus");
    }

    // --- Bonus round: event 0x4f's diamond table (0x408b14) and the timed
    //     points of mode 2 (0x4050f0) --------------------------------------
    {
        Simulator sim(2);
        Match match(MatchMode::Diamond, &sim);
        Random rng(3);
        match.new_rack(rng);
        match.panel(0).rating = 5000.0f;  // vtable+0xc0 (0x40b8c0): +0xc8
        match.panel(0).penalty = 0.0f;    // +0xcc
        GamePanel panel(0);
        panel.begin_bonus_round(1000);
        check(panel.message() == kMessageBonusRound, "message 0x1397 (0x408cc8)");
        panel.refresh(match, false, true, false, false, -1, false, 1000);
        check(panel.numbers()[2].target() == 5000, "no time elapsed: 5000 points");
        panel.refresh(match, false, true, false, false, -1, false, 11000);
        check(panel.numbers()[2].target() == 4888,
              "10 s lose 111.11 points: ftol(5000 - 111.11) = 4888");
        match.panel(0).add_penalty(250);
        panel.refresh(match, false, true, false, false, -1, false, 11000);
        check(panel.numbers()[2].target() == 4638, "the foul penalty still counts");
    }

    if (failures != 0) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "All game panel tests passed\n";
    return 0;
}
