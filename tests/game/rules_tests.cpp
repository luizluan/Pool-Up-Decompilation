// Tests of the rules of the match (port of FUN_00404950 / 0x403f75 handler
// 0x2f / FUN_00404ac0 / FUN_0040280 / FUN_0040f2f0 / FUN_0040c100).
// Cover modes 0 (two-player 8-ball), 1 (single-player) and 2 (diamond rack, 10 balls).

#include <poolup/game/rules.h>

#include <array>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    if (condition) {
        std::cout << "PASS: " << message << "\n";
    } else {
        std::cout << "FAIL: " << message << "\n";
        ++failures;
    }
}

using poolup::game::Vec2;
using poolup::game::physics::Ball;
using poolup::game::physics::BallState;
using poolup::game::physics::Random;
using poolup::game::physics::Simulator;
using poolup::game::rules::CueCommand;
using poolup::game::rules::Group;
using poolup::game::rules::Match;
using poolup::game::rules::MatchMode;
using poolup::game::rules::Phase;
using poolup::game::rules::UiEvent;

// Collect the emitted interface events.
struct EventLog {
    std::vector<std::pair<int, int>> items;

    void record(int id, int argument) { items.emplace_back(id, argument); }

    [[nodiscard]] int count(int id) const {
        int total = 0;
        for (const auto& item : items) {
            if (item.first == id) {
                ++total;
            }
        }
        return total;
    }

    [[nodiscard]] bool has(int id, int argument) const {
        for (const auto& item : items) {
            if (item.first == id && item.second == argument) {
                return true;
            }
        }
        return false;
    }
};

// Auxiliary simulation: repositions all balls out of danger and returns
// The test ball in the table position.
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
    // --- Shot (handler 0x2f): speed and reset of stroke ------------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });

        const float angle = 0.7f;
        const float power = 250.0f;
        check(match.shoot(angle, power), " applied shot");
        const Ball* cue = sim.ball_at(0);
        check(std::fabs(cue->velocity.x - (-std::cos(angle) * power)) < 1e-4f &&
                  std::fabs(cue->velocity.y - (-std::sin(angle) * power)) < 1e-4f,
              " cue-ball velocity = (-cos(angle), -sin(angle)) * force");
        check(match.phase() == Phase::ShotRunning,
              " shot puts the match in state 0");
        check(match.shot_in_progress(), "Ongoing shot");
        check(match.own_pocket() == -1 && match.foul_pocket() == -1,
              "zeroed pocket records in the shot");
    }

    // --- New rack (FUN_00404950): Bonus matches and groups ------------------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(1);
        match.new_rack(rng);
        const auto& slots = match.bonus_pockets();
        bool faixa = true;
        bool distintas = true;
        for (const auto& slot : slots) {
            if (slot.pocket < 1 || slot.pocket > 6) faixa = false;
        }
        if (slots[0].pocket == slots[1].pocket ||
            slots[1].pocket == slots[2].pocket ||
            slots[0].pocket == slots[2].pocket) {
            distintas = false;
        }
        check(faixa, " Bonus stakes in 1.6");
        check(distintas, " separate bonus pockets");
        check(slots[0].slot_id == 0 && slots[1].slot_id == 1 &&
                  slots[2].slot_id == 2,
              "0/1/2 slots ids (special ball types)");
        check(match.panel(0).group == 0 && match.panel(1).group == 0,
              "zeroed groups (open table)");
        // Determinism: same seed, same pockets.
        Match other(MatchMode::TwoPlayers, &sim);
        Random rng2(1);
        other.new_rack(rng2);
        check(other.bonus_pockets()[0].pocket == slots[0].pocket &&
                  other.bonus_pockets()[1].pocket == slots[1].pocket &&
                  other.bonus_pockets()[2].pocket == slots[2].pocket,
              "deterministic draw with the same seed");
        check(sim.ball_count() == 16 && sim.ball_by_number(0) != nullptr,
              " reconstructed rack in the simulator");
    }

    // --- Assignment of groups in the first hooded (FUN_00404ac0) --------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(3);
        match.new_rack(rng);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });

        // Ball 7 (flat) falls in pocket 1.
        (void)match.shoot(0.0f, 100.0f);
        Ball* seven = setup_ball(sim, 7, 200.0f, 170.5f);
        seven->pocket = 1;
        (void)match.on_pocket(7);
        check(match.panel(0).group == static_cast<int>(Group::Solids),
              " player of the turn gets the group of the potted solid ball");
        check(match.panel(1).group == static_cast<int>(Group::Stripes),
              " opponent gets the complementary group (stripes)");
        check(log.has(static_cast<int>(poolup::game::rules::UiEvent::GroupsAssigned),
                      static_cast<int>(Group::Solids)),
              "0x3d event with player group A");
        check(match.panel(0).potted == 1 && match.panel(1).potted == 0,
              " player panel counts the ball (FUN_0040c100)");
        check(match.phase() == Phase::PottedOwn,
              "capping own ball continues at time (state 5)");
        check(match.own_pocket() == 1, " own registered ball game");
        // The same ball does not count twice (the shotgun is a unique event).
        (void)match.on_pocket(7);
        check(match.panel(0).potted == 2,
              " Repeated events count (no latch at the level of rules)");
    }

    // --- opponent's ball: missing and changing for good --------------------------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(4);
        match.new_rack(rng);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });

        // Groups: player 0 = smooth, player 1 = striped.
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(1).group = static_cast<int>(Group::Stripes);
        match.panel(0).potted = 7;  //  full group (for the called pocket)
        (void)match.shoot(0.0f, 100.0f);

        Ball* twelve = setup_ball(sim, 12, 200.0f, 170.5f);
        twelve->pocket = 3;
        (void)match.on_pocket(12);
        check(match.panel(1).potted == 1, " opponent's ball counts for him");
        check(match.phase() == Phase::PottedOpponent,
              " opponent's ball is missing (state 7)");
        check(match.foul_pocket() == 3, " registered foul pocket");
        check(log.has(static_cast<int>(poolup::game::rules::UiEvent::OpponentBallPocketed), 12),
              "0x39 event with ball number");

        match.on_shot_ended();
        check(match.current_player() == 1,
              " miss passes the turn to the opponent");
        check(log.has(static_cast<int>(poolup::game::rules::UiEvent::PlayerChanged), 1),
              "0x43 event with the new player");
        check(log.has(static_cast<int>(poolup::game::rules::UiEvent::Refresh), 0),
              "0x31 event after exchange");
        check(match.panel(0).called_pocket >= 1,
              " called pocket assigned to the player with closed group "
              "(fallback 1 without own pocket in the shot)");
    }

    // --- Scratch: change and respot of white --------------------------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(5);
        match.new_rack(rng);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });
        (void)match.shoot(0.0f, 100.0f);

        Ball* cue = sim.ball_at(0);
        cue->pocket = 6;
        (void)match.on_pocket(0);
        check(match.phase() == Phase::Scratched, " scratch puts state 9");
        check(log.has(static_cast<int>(poolup::game::rules::UiEvent::BallPocketed), 0),
              "0x38 event for white");

        match.on_shot_ended();
        check(match.current_player() == 1, "Scratch passes the turn");
        check(cue->state == static_cast<int>(BallState::Rolling) &&
                  cue->pocket == 0,
              " cue ball respotted (state 2, pocket 0)");
        check(log.has(static_cast<int>(poolup::game::rules::UiEvent::AfterFoulSwitch), 0),
              "0x44 event in scratch");
    }

    // --- Shot with nothing: pass the turn (state 0 → 0x4045ef) -----------------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(6);
        match.new_rack(rng);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });
        (void)match.shoot(0.0f, 100.0f);
        match.on_shot_ended();
        check(match.current_player() == 1,
              "Swinging without falling down passes the turn");
        check(log.has(static_cast<int>(poolup::game::rules::UiEvent::TurnPassed), 0),
              "0x3f event on the ticket for good");
    }

    // --- Own ball: continues at a time (states 5/6 → 0x404799) ------------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(7);
        match.new_rack(rng);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(1).group = static_cast<int>(Group::Stripes);
        (void)match.shoot(0.0f, 100.0f);

        Ball* five = setup_ball(sim, 5, 200.0f, 170.5f);
        five->pocket = 2;
        (void)match.on_pocket(5);
        match.on_shot_ended();
        check(match.current_player() == 0,
              "The ball keeps the time.");
        check(log.has(static_cast<int>(poolup::game::rules::UiEvent::OwnBallPocketed), 0),
              "0x40 event in continuation");
        check(match.phase() == Phase::PottedOwn, "status back to 5");
    }

    // --- Bonus game: consumption and events ------------------------------------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(8);
        match.new_rack(rng);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(1).group = static_cast<int>(Group::Stripes);
        const int bonus_pocket = match.bonus_pockets()[1].pocket;
        (void)match.shoot(0.0f, 100.0f);

        Ball* three = setup_ball(sim, 3, 200.0f, 170.5f);
        three->pocket = bonus_pocket;
        (void)match.on_pocket(3);
        check(match.bonus_pockets()[1].pocket == 0,
              " bonus game consumed after use");
        check(match.bonus_pockets()[1].scorer == 0,
              " player registered in the bonus pocket");
        check(log.has(static_cast<int>(poolup::game::rules::UiEvent::BonusPocket), 1),
              "0x3a event with slot index");
        check(log.has(static_cast<int>(poolup::game::rules::UiEvent::BallPocketed), -3),
              "0x38 negative event for ball in bonus pocket");

        // Second ball in the same pocket: no bonus (already consumed).
        log.items.clear();
        Ball* four = setup_ball(sim, 4, 200.0f, 170.5f);
        four->pocket = bonus_pocket;
        (void)match.on_pocket(4);
        check(!log.has(static_cast<int>(poolup::game::rules::UiEvent::BonusPocket), 1),
              "Dipped game does not give bonus again");
    }

    // --- Ball 8: called pocket ----------------------------------------------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(9);
        match.new_rack(rng);
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(1).group = static_cast<int>(Group::Stripes);

        // Close the group with seven cool hoodies (each keeps the turn
        // and, on the seventh, the end of the shot attributes the called pocket).
        for (int n = 1; n <= 7; ++n) {
            (void)match.shoot(0.0f, 100.0f);
            Ball* ball = setup_ball(sim, n, 200.0f, 170.5f);
            ball->pocket = (n % 6) + 1;
            (void)match.on_pocket(n);
            match.on_shot_ended();
            check(match.current_player() == 0,
                  "legal pot " + std::to_string(n) + "  Keeps the turn");
        }
        const int called = match.panel(0).called_pocket;
        check(called >= 1 && called <= 6,
              " called pocket assigned when closing the group (1..6)");
        check(match.panel(0).potted == 7, " seven balls counted");

        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });
        (void)match.shoot(0.0f, 100.0f);
        Ball* eight = setup_ball(sim, 8, 200.0f, 170.5f);
        eight->pocket = called;
        (void)match.on_pocket(8);
        check(match.phase() == Phase::EightBallDown,
              "8 in the called pocket closes the match (state 2 of the path 0)");
        check(match.panel(0).potted == 8 && match.panel(0).score == 8,
              "8 ball counted with called pocket (FUN_0040c100)");
        check(match.winner_by_eight() == 0, " player 0 won by ball 8");

        // 8 in the wrong pocket: status 4 + message.
        (void)match.shoot(0.0f, 100.0f);
        Ball* eight2 = setup_ball(sim, 8, 200.0f, 170.5f);
        eight2->pocket = (called % 6) + 1;
        (void)match.on_pocket(8);
        check(match.phase() == Phase::EightBallWrongPocket,
              "8 in the wrong pocket: state 4");
        match.on_shot_ended();
        check(log.has(static_cast<int>(poolup::game::rules::UiEvent::Message), 0),
              "0x3e event (message) in the wrong pocket");
        check(match.winner_by_eight() == 0,
              "8 without uncounted singing (panel continues with 8 of the right)");
    }

    // --- Bola especial (FUN_0040f2f0) ---------------------------------------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(10);
        match.new_rack(rng);
        auto& slots = match.bonus_pockets();
        slots[0].slot_id = 0;
        slots[0].ball = 9;
        slots[1].slot_id = 1;
        slots[1].ball = 10;
        slots[2].slot_id = 2;
        slots[2].ball = 11;

        match.assign_special_ball(0);
        match.assign_special_ball(1);
        match.assign_special_ball(2);
        check(sim.ball_by_number(9)->state ==
                  static_cast<int>(BallState::SpecialPot),
              " type 0 → status 3 (special A/respot)");
        check(sim.ball_by_number(10)->state ==
                  static_cast<int>(BallState::Magnetic),
              " type 1 → state 4 (magnetic)");
        check(sim.ball_by_number(11)->state ==
                  static_cast<int>(BallState::Impulse),
              " type 2 → status 5 (random impulse)");

        // Off track: nothing happens.
        Ball* twelve = sim.ball_by_number(12);
        const int antes = twelve->state;
        match.assign_special_ball(3);
        check(twelve->state == antes, " Invalid slot is ignored");
    }

    // --- Bonus offer and pick: player +0x8c states 2/4/3 -------------------------
    // FUN_0040c170 (offer, 2), GameScreen event 0x15 button 0x30fb (0x409112,
    // 2 -> 4), FUN_0040c190 (type, 4 -> 3), FUN_0040c1d0 (pick).
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(12);
        match.new_rack(rng);
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(1).group = static_cast<int>(Group::Stripes);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });

        // The player's +0x8c starts at 0 (constructor 0x40b776), so the type
        // buttons stay closed until an offer is accepted.
        check(!match.choose_bonus_type(1),
              "type choice rejected before any offer (+0x8c = 0, gate 0x40c19c reads 4)");
        check(!match.accept_bonus_offer(),
              "0x30fb rejected without a pending offer (0x40911c reads 2)");
        check(!match.decline_bonus_offer(),
              "0x30fc rejected without a pending offer (0x409170 reads 2)");

        match.begin_bonus_choice();
        check(log.has(static_cast<int>(UiEvent::BeginBonusChoice), 0),
              "0x4d emitted by begin_bonus_choice (0x40c170)");
        check(!match.choose_bonus_type(1),
              "type choice still rejected while the offer is pending (state 2)");
        check(match.accept_bonus_offer(), "0x30fb accepts the offer (state 2 -> 4)");
        check(!match.accept_bonus_offer(), "a second 0x30fb is rejected (state is 4)");

        check(!match.choose_bonus_type(3), "type 3 is out of [0, 3)");
        check(!match.choose_bonus_type(-1), "type -1 is out of [0, 3)");
        check(match.choose_bonus_type(1), "type 1 (magnetic) accepted (state 4 -> 3)");
        check(match.pending_bonus_type() == 1, "player+0xc0 holds the chosen type");

        // Player 0 does not hold bonus 1: 0x40c204 takes the failure path.
        match.try_assign_bonus_ball(/*ball_number=*/9,
                                     /*ball_group=*/static_cast<int>(Group::Stripes));
        check(log.has(static_cast<int>(UiEvent::CancelBonusChoice), 0),
              "0x4c when the player does not hold the chosen bonus (0x40c204)");
        check(match.pending_bonus_type() == -1,
              "pending type cleared after a rejected pick (0x40c2c7)");
        check(match.bonus_pockets()[1].ball == 0,
              "the bonus slot is untouched by the rejected pick");

        // The failure path set the state back to 4, so the type buttons reopen.
        match.panel(0).held_bonus[1] = true;
        check(match.choose_bonus_type(1),
              "type choice reopened by the failure path (0x40c2d1 sets 4)");
        log.items.clear();
        match.try_assign_bonus_ball(9, static_cast<int>(Group::Solids));
        check(log.has(static_cast<int>(UiEvent::CancelBonusChoice), 0),
              "a ball of the current player's own group is rejected (0x40c268)");
        check(match.panel(0).held_bonus[1], "a rejected pick keeps the bonus");

        check(match.choose_bonus_type(1), "type choice reopened again");
        log.items.clear();
        match.try_assign_bonus_ball(0, static_cast<int>(Group::Stripes));
        check(log.has(static_cast<int>(UiEvent::CancelBonusChoice), 0),
              "the cue ball / no-ball-found sentinel (number <= 0) is rejected (0x40c256)");

        // A cue command rewrites the same +0x8c field (0x40b9a0 writes 5).
        match.begin_bonus_choice();
        match.on_ball_placed();  // 0x404045 -> +0xe0 on the current player
        check(!match.accept_bonus_offer(),
              "BeginAim overwrites the pending offer state (+0x8c = 5)");
    }

    // --- State-3 hover (0x40c038) and the drop (event 0xe, 0x40c1d0) -----------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(12);
        match.new_rack(rng);
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(1).group = static_cast<int>(Group::Stripes);
        match.panel(0).held_bonus[1] = true;
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });

        match.hover_bonus_ball(9, static_cast<int>(Group::Stripes));
        check(log.count(0x46) == 0, "no hover outside state 3 (0x40bbf0 jump table)");
        match.begin_bonus_choice();
        check(match.accept_bonus_offer() && match.choose_bonus_type(1), "state 3 reached");
        check(match.bonus_hover_candidate() == -1, "+0xc4 starts at -1");

        match.hover_bonus_ball(-1, 0);
        check(log.count(0x46) == 0, "no ball under the cursor and no candidate: no event (0x40c090)");
        match.hover_bonus_ball(9, static_cast<int>(Group::Stripes));
        check(log.has(0x46, 1) && match.bonus_pockets()[1].ball == 9,
              "an opposing ball becomes the candidate: slot +0xc and event 0x46");
        check(match.bonus_hover_candidate() == 9, "+0xc4 = 9");
        log.items.clear();
        match.hover_bonus_ball(9, static_cast<int>(Group::Stripes));
        check(log.count(0x46) == 0, "an unchanged candidate sends nothing (0x40c090)");
        match.hover_bonus_ball(3, static_cast<int>(Group::Solids));
        check(log.has(0x46, 1) && match.bonus_pockets()[1].ball == -1,
              "an own-group ball clears the candidate (0x40c083)");
        match.hover_bonus_ball(0, 1);
        check(match.bonus_hover_candidate() == -1, "group 1 (cue ball) is never a candidate (0x40c087)");

        match.hover_bonus_ball(11, static_cast<int>(Group::Stripes));
        log.items.clear();
        match.drop_bonus_ball();  // event 0xe -> 0x40c1d0 with the last candidate
        check(log.has(static_cast<int>(UiEvent::AssignSpecialBall), 1),
              "the drop commits the hovered ball (0x3b, type 1)");
        check(match.bonus_pockets()[1].ball == 11 && !match.panel(0).held_bonus[1],
              "slot ball 11, bonus released");

        // A drop with no candidate fails back to state 4 (0x4c).
        match.begin_bonus_choice();
        check(match.accept_bonus_offer(), "offer reopened");
        match.panel(0).held_bonus[2] = true;
        check(match.choose_bonus_type(2), "type 2");
        log.items.clear();
        match.drop_bonus_ball();
        check(log.has(static_cast<int>(UiEvent::CancelBonusChoice), 0) &&
                  match.bonus_choice_state() == 4,
              "a drop without a candidate cancels back to state 4");
    }

    // --- Held bonus defers the foul switch; 0x3b assigns, then switches --------
    // 0x4046e9 -> +0xe8 (0x40b9d0) != 0 -> 0x40478e +0xf0 (0x40c170); the
    // pick emits 0x3b from the player node, whose parent is the Match node
    // (0x42afe0), so 0x403f50 case 0x40406e runs before the GameScreen.
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(4);
        match.new_rack(rng);
        EventLog log;
        std::vector<int> order;  // UI event ids, and 0x1000 + cue command
        std::vector<std::pair<int, int>> cue_calls;
        match.set_ui_handler([&](int id, int arg) {
            log.record(id, arg);
            order.push_back(id);
        });
        match.set_cue_handler([&](int player, CueCommand command, int) {
            cue_calls.emplace_back(player, static_cast<int>(command));
            order.push_back(0x1000 + static_cast<int>(command));
        });
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(1).group = static_cast<int>(Group::Stripes);
        match.panel(0).held_bonus[1] = true;  // player 0 holds the magnetic bonus
        (void)match.shoot(0.0f, 100.0f);
        Ball* twelve = setup_ball(sim, 12, 200.0f, 170.5f);
        twelve->pocket = 3;
        (void)match.on_pocket(12);
        check(match.phase() == Phase::PottedOpponent, "opponent ball potted (state 7)");

        log.items.clear();
        order.clear();
        cue_calls.clear();
        match.on_shot_ended();
        check(match.current_player() == 0,
              "a held bonus defers the turn switch (0x404712 -> 0x40478e)");
        check(log.has(static_cast<int>(UiEvent::BeginBonusChoice), 0),
              "0x4d: the bonus offer opens (+0xf0 = 0x40c170)");
        check(log.count(static_cast<int>(UiEvent::PlayerChanged)) == 0 && cue_calls.empty(),
              "no player change and no cue command while the offer is pending");

        check(match.accept_bonus_offer(), "0x30fb accepted");
        check(match.choose_bonus_type(1), "magnetic chosen");
        log.items.clear();
        order.clear();
        cue_calls.clear();
        match.try_assign_bonus_ball(10, static_cast<int>(Group::Stripes));
        check(sim.ball_by_number(10)->state == static_cast<int>(BallState::Magnetic),
              "0x3b reaches case 0x40406e: assign_special_ball(slot 1) (0x404091)");
        check(match.bonus_pockets()[1].ball == 10 && match.bonus_pockets()[1].scorer == -1,
              "the slot receives the ball (+0xc) and scorer -1 (+0x8)");
        check(!match.panel(0).held_bonus[1], "the used bonus is released (0x40c29e)");
        check(match.current_player() == 1,
              "the deferred switch runs after the assignment (0x404096, state 7)");
        const std::vector<int> expected{
            static_cast<int>(UiEvent::PlayerChanged),       // 0x40414f
            static_cast<int>(UiEvent::Refresh),             // 0x40415c
            0x1000 + static_cast<int>(CueCommand::BeginAim),  // 0x40417f
            static_cast<int>(UiEvent::AssignSpecialBall),   // GameScreen 0x408d1d last
        };
        check(order == expected,
              "event order: 0x43, 0x31, BeginAim on the new player, then 0x3b");
        check(log.has(static_cast<int>(UiEvent::PlayerChanged), 1), "0x43 names player 1");
        check(cue_calls.size() == 1 && cue_calls[0].first == 1,
              "BeginAim goes to the new current player");
        check(!match.choose_bonus_type(0),
              "player 1 has no open type choice after the switch");
    }

    // --- Declining the offer (0x30fc -> event 0x3c, 0x404096) on a scratch ------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(5);
        match.new_rack(rng);
        EventLog log;
        std::vector<int> order;
        std::vector<std::pair<int, int>> cue_calls;
        match.set_ui_handler([&](int id, int arg) {
            log.record(id, arg);
            order.push_back(id);
        });
        match.set_cue_handler([&](int player, CueCommand command, int placement) {
            cue_calls.emplace_back(player, placement);
            order.push_back(0x1000 + static_cast<int>(command));
        });
        match.panel(0).held_bonus[0] = true;
        match.bonus_pockets()[0].ball = 9;
        (void)match.shoot(0.0f, 100.0f);
        Ball* cue = sim.ball_at(0);
        cue->pocket = 6;
        (void)match.on_pocket(0);
        check(match.phase() == Phase::Scratched, "scratch (state 9)");

        match.on_shot_ended();
        check(match.current_player() == 0 &&
                  log.has(static_cast<int>(UiEvent::BeginBonusChoice), 0),
              "a held bonus also defers the scratch switch (0x404658 -> 0x40478e)");

        log.items.clear();
        order.clear();
        cue_calls.clear();
        const int nine_before = sim.ball_by_number(9)->state;
        check(match.decline_bonus_offer(),
              "0x30fc declines the offer and sends 0x3c to the table (0x409184)");
        check(match.current_player() == 1, "the deferred scratch switch runs (state 9)");
        const std::vector<int> expected{
            static_cast<int>(UiEvent::PlayerChanged),          // 0x4040d6
            static_cast<int>(UiEvent::AfterFoulSwitch),        // 0x4040e3
            0x1000 + static_cast<int>(CueCommand::BallInHand),  // 0x404108 (+0xdc(0))
        };
        check(order == expected, "event order: 0x43, 0x44, BallInHand(0)");
        check(cue_calls.size() == 1 && cue_calls[0].first == 1 && cue_calls[0].second == 0,
              "ball in hand on the whole table for the new player");
        check(cue->state == static_cast<int>(BallState::Rolling) && cue->pocket == 0,
              "cue ball respotted (0x40411c: state 2, pocket 0)");
        check(log.count(static_cast<int>(UiEvent::AssignSpecialBall)) == 0 &&
                  sim.ball_by_number(9)->state == nine_before,
              "declining assigns no special ball");
        check(match.panel(0).held_bonus[0], "declining keeps the bonus");
        check(!match.decline_bonus_offer(), "the new player has no pending offer");
    }

    // --- Case 0x3b gates (0x40406e): mode 0, type in [0, 3), simulator --------
    {
        Simulator sim(0);
        Match solo(MatchMode::Solo, &sim);
        Random rng(3);
        solo.new_rack(rng);
        solo.bonus_pockets()[1] = {1, 0, -1, 10};
        const int ten_before = sim.ball_by_number(10)->state;
        solo.on_bonus_assigned(1);
        check(sim.ball_by_number(10)->state == ten_before,
              "no special ball outside mode 0 (this+0x20 = table+0x88 mode, 0x404071)");

        Match two(MatchMode::TwoPlayers, &sim);
        Random rng2(3);
        two.new_rack(rng2);
        two.bonus_pockets()[1] = {1, 0, -1, 10};
        two.on_bonus_assigned(3);
        check(sim.ball_by_number(10)->state == ten_before, "type 3 is out of [0, 3) (0x404080)");
        two.on_bonus_assigned(1);
        check(sim.ball_by_number(10)->state == static_cast<int>(BallState::Magnetic),
              "mode 0 and type 1: assign_special_ball (0x404091)");
        check(two.current_player() == 0,
              "0x404096 switches nothing outside states 7 and 9");

        Match no_sim(MatchMode::TwoPlayers, nullptr);
        no_sim.on_bonus_assigned(1);  // this+0x24 == 0 (0x404087): no call, no crash
        check(true, "no simulator: case 0x3b skips the assignment");
    }

    // --- Simulator::find_ball_near (FUN_0040f0c0) ------------------------------
    {
        Simulator sim(0);
        Ball* nine = setup_ball(sim, 9, 300.0f, 170.0f);
        check(sim.find_ball_near(Vec2{300.0f, 170.0f}) == nine,
              "a rolling ball under the point is found");
        check(sim.find_ball_near(Vec2{0.0f, 0.0f}) == nullptr,
              "no ball far from every point");

        nine->state = static_cast<int>(BallState::Stopped);
        check(sim.find_ball_near(Vec2{300.0f, 170.0f}) == nullptr,
              "a stopped ball is ignored, same filter as can_place (0x40f03d)");

        nine->state = static_cast<int>(BallState::Pocketed);
        check(sim.find_ball_near(Vec2{300.0f, 170.0f}) == nullptr,
              "a pocketed ball is ignored");
    }

    // --- First contact (FUN_00405190): missing and progressing phase ----------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(11);
        match.new_rack(rng);
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(1).group = static_cast<int>(Group::Stripes);
        (void)match.shoot(0.0f, 100.0f);

        // First contact on the opponent's ball: immediate foul (phase 9
        // in mode 0) and event 0x3f.
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });
        match.on_collision(0x000c);  //  white (0) played the 12 (street): package = 0*0x100
        check(match.phase() == Phase::Scratched,
              " first contact in the opponent's ball is missing (phase 9)");
        check(log.has(static_cast<int>(poolup::game::rules::UiEvent::TurnPassed), 0),
              "0x3f event missing first contact");

        // The collision is also passed on (sound effect).
        EventLog log2;
        match.set_ui_handler([&](int id, int arg) { log2.record(id, arg); });
        match.on_collision(0x0005);
        check(log2.has(0x35, 0x0005), " collision passed with packaged pair");

        // Next contacts do not change anything (missing has already been noted).
        match.on_collision(0x0002);
        check(match.phase() == Phase::Scratched,
              " later contacts do not exacerbate the lack");
    }
    {
        // First legal contact: phase 0 → 1; stringing then holds 6.
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(12);
        match.new_rack(rng);
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(1).group = static_cast<int>(Group::Stripes);
        (void)match.shoot(0.0f, 100.0f);
        match.on_collision(0x0005);  //  white touched to 5 (cool)
        check(match.phase() == Phase::Secondary,
              " first legal contact advances 0 → 1");
        Ball* five = setup_ball(sim, 5, 200.0f, 170.5f);
        five->pocket = 1;
        (void)match.on_pocket(5);
        check(match.phase() == Phase::PottedOwnAgain,
              "potting after legal contact: 1 → 6");
    }
    {
        // In the 8 without called pocket: missing; with singing and phase 0: cool (0 → 1).
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        Random rng(13);
        match.new_rack(rng);
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(1).group = static_cast<int>(Group::Stripes);
        (void)match.shoot(0.0f, 100.0f);
        match.on_collision(0x0008);  // White played the 8 without singing
        check(match.phase() == Phase::Scratched,
              "Touching the 8 without called pocket is foul");

        Simulator sim2(0);
        Match match2(MatchMode::TwoPlayers, &sim2);
        Random rng2(14);
        match2.new_rack(rng2);
        match2.panel(0).group = static_cast<int>(Group::Solids);
        match2.panel(1).group = static_cast<int>(Group::Stripes);
        match2.panel(0).potted = 7;
        match2.panel(0).called_pocket = 4;
        (void)match2.shoot(0.0f, 100.0f);
        match2.on_collision(0x0008);  // with singing: cool
        check(match2.phase() == Phase::Secondary,
              " playing in 8 with called pocket is cool (0 → 1)");
    }

    // --- Mode 1 (ground): own ball, scan and groups -------------------
    {
        Simulator sim(0);
        Match match(MatchMode::Solo, &sim);
        Random rng(20);
        match.new_rack(rng);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });
        (void)match.shoot(0.0f, 100.0f);

        // A rolling stripe (will be removed by the 0x404ac0 scan).
        Ball* stripe = sim.ball_by_number(10);
        Ball* solid = setup_ball(sim, 3, 200.0f, 170.5f);
        stripe->state = static_cast<int>(BallState::Rolling);
        solid->pocket = 2;
        (void)match.on_pocket(3);

        check(match.panel(0).group == static_cast<int>(Group::Solids),
              " solo: group of the first potted ball defines panel group A");
        check(match.phase() == Phase::PottedOwn,
              " solo: own ball continues at time (state 5)");
        check(log.has(static_cast<int>(UiEvent::GroupsAssigned),
                      static_cast<int>(Group::Solids)),
              "solo: 0x3d event with assigned group");
        check(stripe->state == static_cast<int>(BallState::Stopped),
              " solo: a rolling ball from the opposite group is removed (0x40f150)");
        check(stripe->exploded,
              " solo: the removed ball is marked exploded so the renderer hides"
              " it (FUN_004100a0); without this it kept drawing with no"
              " collision");
        check(match.current_player() == 0, "solo: player of the turn remains 0");
    }

    // --- Mode 1 (ground): ball of the opposite group is missing (0x39) ----------------
    {
        Simulator sim(0);
        Match match(MatchMode::Solo, &sim);
        Random rng(21);
        match.new_rack(rng);
        match.panel(0).group = static_cast<int>(Group::Solids);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });
        (void)match.shoot(0.0f, 100.0f);

        Ball* twelve = setup_ball(sim, 12, 200.0f, 170.5f);
        twelve->pocket = 3;
        (void)match.on_pocket(12);
        check(match.phase() == Phase::PottedOpponent,
              " solo: ball of the opposite group turns missing (state 7)");
        check(match.foul_pocket() == 3, " solo: registered foul pocket");
        check(log.has(static_cast<int>(UiEvent::OpponentBallPocketed), 12),
              "solo: 0x39 event with ball number");

        match.on_shot_ended();
        check(match.current_player() == 0,
              "solo: end of shot does not change the player");
        check(log.has(static_cast<int>(UiEvent::Refresh), 0),
              "solo: 0x31 event when solving the foul");
    }

    // --- Mode 1 (single-player): unhusked shot and scrap (table 0x404838) ----
    {
        Simulator sim(0);
        Match match(MatchMode::Solo, &sim);
        Random rng(22);
        match.new_rack(rng);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });
        (void)match.shoot(0.0f, 100.0f);
        match.on_shot_ended();
        check(match.phase() == Phase::PottedOpponent,
              " solo: shot with nothing records phase 7");
        check(log.has(static_cast<int>(UiEvent::TurnPassed), 0),
              "solo: 0x3f event on the pass for good");
        check(log.has(static_cast<int>(UiEvent::Refresh), 0),
              "solo: 0x31 event after the passage for good");

        // Scratch: Phase 9 in the fit and respot at the end of the shot.
        (void)match.shoot(0.0f, 100.0f);
        Ball* cue = sim.ball_at(0);
        cue->pocket = 6;
        (void)match.on_pocket(0);
        check(match.phase() == Phase::Scratched,
              "Solo: cue ball potted puts phase 9");
        match.on_shot_ended();
        check(cue->state == static_cast<int>(BallState::Rolling) &&
                  cue->pocket == 0,
              "Solo: Cue ball respotted (State 2, pocket 0)");
        check(log.has(static_cast<int>(UiEvent::AfterFoulSwitch), 0),
              "solo: 0x44 event no scratch");
        check(match.current_player() == 0,
              "solo: scratch does not change the player");
    }

    // --- Mode 1 (single-player): 8-ball ends with 0x41 event argument 0 --------
    {
        Simulator sim(0);
        Match match(MatchMode::Solo, &sim);
        Random rng(23);
        match.new_rack(rng);
        match.panel(0).group = static_cast<int>(Group::Solids);
        match.panel(0).potted = 7;
        match.panel(0).called_pocket = 4;
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });
        (void)match.shoot(0.0f, 100.0f);
        Ball* eight = setup_ball(sim, 8, 200.0f, 170.5f);
        eight->pocket = 4;
        (void)match.on_pocket(8);
        check(match.phase() == Phase::EightBallDown,
              "solo: 8 in the called pocket closes the match");
        match.on_shot_ended();
        check(log.has(static_cast<int>(UiEvent::GameOver), 0),
              "solo: 0x41 event with argument 0");
        check(match.winner_by_eight() == 0, "solo: panel A won by 8");
    }

    // --- Mode 2 (loose): panel status and phase 5 ------------------------
    {
        Simulator sim(2);
        Match match(MatchMode::Diamond, &sim);
        Random rng(24);
        match.new_rack(rng);
        check(sim.ball_count() == 10, "diamond mode racks 10 balls");
        check(match.panel(0).group == static_cast<int>(Group::Diamond),
              " diamond: panel A starts in group 5");
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });

        (void)match.shoot(0.0f, 100.0f);
        Ball* three = sim.ball_by_number(3);
        three->pocket = 2;
        (void)match.on_pocket(3);
        check(match.panel(0).potted == 1, " diamond: ball accounted for");
        check(match.phase() == Phase::PottedOwn,
              "diamond: potting sets phase 5");

        match.on_shot_ended();
        check(match.phase() == Phase::PottedOwn,
              " diamond: phase 5 continues at a time (without changing phase)");
        check(log.has(static_cast<int>(UiEvent::OwnBallPocketed), 0),
              "diamond: 0x40 event with the player of the turn");
        check(log.has(static_cast<int>(UiEvent::Refresh), 0),
              " diamond: 0x31 event after stroke");
    }

    // --- Mode 2 (loose): shot with nothing (phase 0) and end of departure (0x4a) -
    {
        Simulator sim(2);
        Match match(MatchMode::Diamond, &sim);
        Random rng(25);
        match.new_rack(rng);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });

        (void)match.shoot(0.0f, 100.0f);
        match.on_shot_ended();
        check(match.phase() == Phase::ShotRunning,
              " diamond: shot with nothing keeps phase 0");
        check(log.has(static_cast<int>(UiEvent::OwnBallPocketed), 0),
              " diamond: phase 0 emits 0x40 (continue playing)");

        // Nine rhombus balls close the match in phase 2.
        for (int n = 1; n <= 9; ++n) {
            (void)match.shoot(0.0f, 100.0f);
            Ball* ball = sim.ball_by_number(n);
            ball->pocket = 1;
            (void)match.on_pocket(n);
        }
        check(match.panel(0).potted == 9, " diamond: nine balls accounted for");
        check(match.phase() == Phase::EightBallDown,
              " diamond: the ninth ball closes the match (phase 2)");
        log.items.clear();
        match.on_shot_ended();
        check(log.has(static_cast<int>(UiEvent::DiamondGameOver), 0),
              " diamond: 0x4a event closes match");
        check(match.winner_by_eight() == -1,
              " diamond: winner_by_eight does not apply (no ball 8)");
    }

    // --- Mode 2 (loose): cue ball potted (phase 9) ----------------------
    {
        Simulator sim(2);
        Match match(MatchMode::Diamond, &sim);
        Random rng(26);
        match.new_rack(rng);
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });

        (void)match.shoot(0.0f, 100.0f);
        Ball* cue = sim.ball_at(0);
        cue->pocket = 5;
        (void)match.on_pocket(0);
        check(match.phase() == Phase::Scratched,
              " diamond: cue ball potted puts phase 9");
        check(log.has(static_cast<int>(UiEvent::TurnPassed), 0),
              "diamond: 0x3f event with the player of the turn");

        match.on_shot_ended();
        check(cue->state == static_cast<int>(BallState::Rolling) &&
                  cue->pocket == 0,
              "diamond: cue ball respotted at the end of the shot");
        check(log.has(static_cast<int>(UiEvent::AfterFoulSwitch), 0),
              " diamond: 0x44 event in scratch");
    }

    // --- Cue widget calls (+0xdc ball in hand, +0xe0 aim) ---------------
    {
        Simulator sim(0);
        Match match(MatchMode::TwoPlayers, &sim);
        std::vector<std::array<int, 3>> calls;
        match.set_cue_handler([&](int player, CueCommand command, int placement) {
            calls.push_back({player, static_cast<int>(command), placement});
        });
        Random rng(1);
        match.new_rack(rng);
        check(calls.size() == 1 && calls[0] == std::array<int, 3>{0, 0xdc, 1},
              "0x404aa9: new rack gives player 0 the ball in hand, placement 1");

        calls.clear();
        EventLog log;
        match.set_ui_handler([&](int id, int arg) { log.record(id, arg); });
        match.on_ball_placed();
        check(log.count(0x31) == 1 && calls.size() == 1 &&
                  calls[0] == std::array<int, 3>{0, 0xe0, 0},
              "0x404045: ball placed sends 0x31 and starts aiming");

        // Nothing pocketed (0x4045ef): foul, the opponent places anywhere.
        calls.clear();
        (void)match.shoot(0.0f, 0.0f);
        match.on_shot_ended();
        check(match.current_player() == 1 && calls.size() == 1 &&
                  calls[0] == std::array<int, 3>{1, 0xdc, 0},
              "0x4046bb: after the foul player 1 places on the whole table");
    }
    {
        Simulator sim(0);
        Match match(MatchMode::Solo, &sim);
        std::vector<std::array<int, 3>> calls;
        match.set_cue_handler([&](int player, CueCommand command, int placement) {
            calls.push_back({player, static_cast<int>(command), placement});
        });
        Random rng(1);
        match.new_rack(rng);
        calls.clear();
        (void)match.shoot(0.0f, 0.0f);
        match.on_shot_ended();
        check(calls.size() == 1 && calls[0] == std::array<int, 3>{0, 0xe0, 0},
              "0x404510: solo miss keeps aiming without ball in hand");

        // Scratch (phase 9): the ball in hand is limited to the head string
        // column (0x404550 pushes 2 before +0xdc at 0x404554).
        calls.clear();
        (void)match.shoot(0.0f, 100.0f);
        sim.ball_at(0)->pocket = 6;
        (void)match.on_pocket(0);
        match.on_shot_ended();
        check(calls.size() == 1 && calls[0] == std::array<int, 3>{0, 0xdc, 2},
              "0x404554: solo scratch places on the head string (placement 2)");
    }

    // --- Table mode chosen by the game screen (0x407b6a..0x407c04) -------
    check(poolup::game::rules::table_mode_for(true) == MatchMode::Solo,
          "0x407bc2: one player creates the table in mode 1");
    check(poolup::game::rules::table_mode_for(false) == MatchMode::TwoPlayers,
          "0x407bfb: two players create the table in mode 0");

    if (failures == 0) {
        std::cout << "\nAll rule tests passed.\n";
        return 0;
    }
    std::cout << "\n" << failures << " rule test(s) failed.\n";
    return 1;
}
