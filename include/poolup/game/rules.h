#ifndef POOLUP_GAME_RULES_H
#define POOLUP_GAME_RULES_H

// ============================================================================
// Starting rules — state machine port of original torque.
//
// FUN_00403c00 @0x403c00 — table builder (mode, players, yes)
// FUN_00404950 @0x404950 — new rack (bonus hunting, groups, panels)
//   handler 0x2f @0x403f75 — shot (cue-ball velocity)
// FUN_00404ac0 @ 0x404ac0 — 0x37 event: groups,
//                             bonus, 8-ball, fouls
// FUN_0040f2f0 @0x40f2f0 — applies special ball (types 0/1/2)
// FUN_0040c100 @0x40c100 — panel: billing ball
// FUN_0040280 @0x404280 — end of shot (0x4041d0 detects yes stopped):
//                            8th singing game and state resolution
//                            (jump table 0x404860 in mode 0)
//
// Table object fields (FUN_00403c00) mapped on port:
//
//  +0x88 mode — 0 = 2 players, 1 = solo, 2 = rhombus (10 balls)
//  +0x8c yes — pointer for the physics simulator
//  +0x9c/+0xa0 Player Panels A/B (solo/diamante: Only A)
//  +0xa4  current_player (0/1)
//  +0xa8 phase — match status (0.9, -1 = no game)
//  +0xac own_pocket — Last ball cap cap (-1)
//  +0xb0 foul_pocket — opponent's last ball (-1)
//  +0xb4..+0xe3 three 16-byte slots: rack bonus slots
//                {slot_id, pocket (1..6), player, ...}
//  +0x94  shot_in_progress
//
// Player panel (FUN_0040b730) — fields used by the rules:
//
// vtable+0xa0/+0xa4 — group (get/set): 0 = open table, 2 = smooth table,
//                      3 = striped, 5 = diamond balls
//  +0xa0 potted — balls of the group itself hooded (FUN_0040c100)
//  +0xa4 score — "valendo" hooded (flag = 1)
//  +0xa8 called — 8 ball strut (0 = none; assigned in
//                       end of shot when potted== 7)
//
// Reissued interface events (same binary ids):
//
//  0x31 update panel/table 0x3b assign special ball (slot)
//  0x32 (repass) 0x3d assigned groups (group A)
//  0x38 capped ball (no; negative = bonus)
//  0x39 opponent's ball (lack) 0x3e message (8 in wrong pocket)
//  0x3a bonus pocket record 0x3f pass time (player)
//  0x40 own ball hooded 0x41 end game (player)
//  0x43 player of the time (new) 0x44 (after default exchange)
//  0x4a end of diamond departure (mode 2)
//
// Scope: the three modes of the original port. Mode 0 = two-player 8-ball
// (jump table 0x404860), mode 1 = single-player (0x404838) and mode 2 = diamond rack with 10
// balls (byte table 0x40482c + jump table 0x40481c).
//
// Identifiers in English, comments in Portuguese.
// ============================================================================

#include <array>
#include <cstdint>
#include <functional>

#include <poolup/game/physics.h>

namespace poolup::game::rules {

using physics::Ball;
using physics::Random;
using physics::Simulator;

// Game modes (this+0x88).
enum class MatchMode : int {
    TwoPlayers = 0,
    Solo = 1,
    Diamond = 2,
};

// Game screen constructor (0x407b6a..0x407c04): it reads option 0xb, the
// application's one-player flag (+0xe4, set to 1 by 0x409e80 and not read
// from poolemup.ini), with a default of 1. One player creates the table
// object 0x301c through 0x403c00 with mode 1 (0x407bc2); two players
// create it with mode 0 (0x407bfb).
[[nodiscard]] constexpr MatchMode table_mode_for(bool one_player) noexcept {
    return one_player ? MatchMode::Solo : MatchMode::TwoPlayers;
}

// Departure states (this+0xa8; the original uses -1 before the first rack).
enum class Phase : int {
    NoGame = -1,
    ShotRunning = 0,           //  shot in progress, nothing noted
    Secondary = 1,             //  variant (resolution equal to 7/8)
    EightBallDown = 2,         // 8 ball fitted: game closed
    EightBallCalled = 3,       // 8 Fitted in the called pocket
    EightBallWrongPocket = 4,  // 8 in the wrong pocket (or along with foul)
    PottedOwn = 5,             //  own ball: continue at a time
    PottedOwnAgain = 6,
    PottedOpponent = 7,        //  opponent ball: pass the turn
    PottedOpponentAgain = 8,
    Scratched = 9,             //  cue ball fitted
};

// Ball groups (ball+0x38).
enum class Group : int {
    None = 0,     //  open table / no group
    Cue = 1,      //  cue ball
    Solids = 2,   //  balls 1-7
    Stripes = 3,  // 9-15 balls
    Eight = 4,    // bola 8
    Diamond = 5,  //  diamond-mode balls
};

// Points taken by every foul: vtable+0xc8(0xfa) on the player object
// (0x40449b, 0x4045ef, 0x404b53, 0x404ba5, 0x404d85, 0x405023, 0x405299,
// 0x4052d6).
inline constexpr int kFoulPenalty = 0xfa;

// Player's panel (FUN_0040b730/FUN_0040c100). In the original this is the
// player object, the same widget as the cue (vtable 0x4520ac); its fields
// are zeroed only by the constructor 0x40b730.
struct PlayerPanel {
    int group = 0;          // vtable+0xa0/+0xa4
    int potted = 0;         // +0xa0
    int score = 0;          // +0xa4
    int called_pocket = 0;  // +0xa8
    int shots = 0;          // +0xb0, incremented when the stroke fires (0x40be84)
    // +0xb4: bonus slot pointers stored by vtable+0xec (0x40b9f0) at index
    // slot_id when the player pockets a ball in a bonus pocket (0x404feb),
    // and cleared when the bonus is used (0x40c29e).
    std::array<bool, 3> held_bonus{};
    float rating = 0.0f;   // +0xc8 = accuracy · 10000.0f (0x40b870)
    float penalty = 0.0f;  // +0xcc

    // 0x40b930 (vtable+0xc8): +0xcc = (float)(points + +0xcc).
    void add_penalty(int points) noexcept {
        penalty = static_cast<float>(static_cast<double>(points) +
                                     static_cast<double>(penalty));
    }

    // 0x40b8e0 (vtable+0xc4): shots > 0 ? min(+0xa4 / shots, 1.0f) : 0.
    // fild / fidiv run with 53-bit precision.
    [[nodiscard]] double accuracy() const noexcept {
        if (shots <= 0) {
            return 0.0;
        }
        const double value = static_cast<double>(score) / static_cast<double>(shots);
        return value > 1.0 ? 1.0 : value;
    }

    // 0x40b870 (vtable+0xbc): with `recompute`, +0xc8 = accuracy · 10000.0f;
    // then ftol(max(+0xc8 - +0xcc, 0)).
    [[nodiscard]] int points(bool recompute) noexcept {
        if (recompute) {
            rating = static_cast<float>(accuracy() * 10000.0);
        }
        const double value =
            static_cast<double>(rating) - static_cast<double>(penalty);
        return value > 0.0 ? static_cast<int>(value) : 0;
    }

    // 0x40b9d0 (vtable+0xe8): number of non-null held bonus pointers.
    [[nodiscard]] int held_bonus_count() const noexcept {
        int count = 0;
        for (const bool held : held_bonus) {
            if (held) {
                ++count;
            }
        }
        return count;
    }

    // FUN_0040c100 — Counts a capped ball.
    // flag = 1 when "validing" (the player's panel of the turn).
    void mark_pot(int ball_group, bool scored) {
        if (ball_group == group) {
            ++potted;
            if (scored) {
                ++score;
            }
        } else if (scored && ball_group == static_cast<int>(Group::Eight) &&
                   called_pocket > 0) {
            // The 8th ball only has a called pocket (0x40c100).
            ++potted;
            ++score;
        }
    }
};

// Interface events (literal binary ids).
enum class UiEvent : int {
    Refresh = 0x31,
    PassAlong = 0x32,
    BallPocketed = 0x38,
    OpponentBallPocketed = 0x39,
    BonusPocket = 0x3a,
    AssignSpecialBall = 0x3b,
    GroupsAssigned = 0x3d,
    Message = 0x3e,
    TurnPassed = 0x3f,
    OwnBallPocketed = 0x40,
    GameOver = 0x41,
    PlayerChanged = 0x43,
    AfterFoulSwitch = 0x44,
    DiamondGameOver = 0x4a,
    BonusBallHover = 0x46,     // FUN_0040c038: argument = slot index
    CancelBonusChoice = 0x4c,  // FUN_0040c1d0 failure path
    BeginBonusChoice = 0x4d,   // FUN_0040c170
};

using UiHandler = std::function<void(int event_id, int argument)>;

// Number of bonus pocket slots (this+0xb4, 3 × 16 bytes).
inline constexpr int kBonusPocketSlots = 3;

// Structure of a bonus pocket slot (16 bytes in the original).
struct BonusPocket {
    int slot_id = 0;    // +0x00 (0/1/2 — used as a FUN_0040f2f0 type)
    int pocket = 0;     // +0x04 (1..6; 0 = no marked pocket)
    int scorer = 0;     // +0x08 (player who fit in; consumed when using)
    int ball = 0;       // +0x0c (special ball number assigned, -1)
};

// Calls the table makes on a player's cue widget (vtable 0x4520ac).
enum class CueCommand : int {
    BeginAim = 0xe0,    // 0x40b9a0: state 5
    BallInHand = 0xdc,  // 0x40b980: state 1 with a placement (+0xd0)
};
using CueHandler = std::function<void(int player, CueCommand command, int placement)>;

class Match {
public:
    // The simulator is external (the table holds both, like 0x403c00).
    Match(MatchMode mode, Simulator* simulator);

    // FUN_00404950 — prepare a new rack: draw the bonus matches (mode 0,
    // 3 separate sets of 1.6 via rand(), zeros the groups and rebuilds
    // the rack in physics. `rng` plays the _rand() of the CRT (Random).
    void new_rack(Random& rng);

    // Handler 0x2f (FUN_00403f75) — applies to the stroke: cue-ball velocity
    // = (-cos(angle)·force, -sin(angle)·force); zeros the state of the stroke.
    // It returns false if there is no yes or white does not exist.
    bool shoot(float angle, float power);

    // Handler 0x37 (FUN_00404ac0, mode 0) — ball attached to the pocket.
    // `ball_number` is wanted in the simulator. It returns false if ignored.
    bool on_pocket(int ball_number);

    // Handler 0x35 — collision: applies the first contact rule
    // (FUN_00405190) when the pair starts in white and passes the event to
    // the application (noise effect).
    void on_collision(int packed_numbers);

    // FUN_0040280 (part of mode 0) — end of stroke: the caller detects the
    // Simulator stopped with swing in progress (0x4041d0). Assigns the pocket
    // 8 ball pitch when a panel completes 7 balls and solves the
    // departure status (change of time, white respot, events).
    void on_shot_ended();

    // FUN_0040f2f0 — applies special ball from the specified bonus slot
    // (types: 0 = special A/respot, 1 = magnetic, 2 = impulse).
    void assign_special_ball(int slot_index);

    // Bonus ("joker") offer. The states live in the current player's +0x8c
    // (vtable+0xd0 0x40b960 / +0xd4 0x40b970), the same field the cue
    // commands write (0x40b980: 1, 0x40b9a0: 5). Flow, all traced:
    //   end of a turn-switching foul with a held bonus (0x404630/0x4046f9,
    //   +0xe8 != 0) -> begin_bonus_choice (2) -> accept_bonus_offer (4) or
    //   decline_bonus_offer (event 0x3c) -> choose_bonus_type (3) ->
    //   try_assign_bonus_ball -> event 0x3b -> on_bonus_assigned.
    // See docs/reverse-engineering/0x40c038-joker-ball-pick.md.

    // FUN_0040c170 (player vtable+0xf0) — state 2 and event 0x4d, which
    // makes the GameScreen open the offer (0x40879a: widgets 0x30fa..0x30fc).
    void begin_bonus_choice();

    // GameScreen event 0x15, button 0x30fb (0x409112) — accepts the offer:
    // state 2 -> 4. The screen then shows message 0x139b and refreshes the
    // panel (0x409136/0x409149). Returns false (nothing changes) unless the
    // current player's state is 2.
    bool accept_bonus_offer();

    // GameScreen event 0x15, button 0x30fc (0x409166) — declines the offer:
    // when the state is 2, sends event 0x3c straight to the table's
    // dispatcher (0x409184), i.e. on_bonus_declined. The state is left at
    // 2; the next cue command overwrites it. Returns false unless state 2.
    bool decline_bonus_offer();

    // FUN_0040c190 — records which bonus type (0/1/2) the player chose.
    // Gate: state 4 (set by accept_bonus_offer or by a failed pick) and
    // `type` in [0, kBonusPocketSlots); then state 3. Rejects silently.
    bool choose_bonus_type(int type);

    // FUN_0040c1d0 — commits the ball under the cursor into the pending
    // bonus slot. `ball_number`/`ball_group` are resolved by the caller
    // (Simulator::find_ball_near, FUN_0040f0c0); pass ball_number <= 0 when
    // no ball was found, matching the original's null-pointer path. Gates:
    // state 3, pending type in range, the player holds that bonus
    // (0x40c204), a simulator (0x40c214), a ball other than the cue ball,
    // and not of the current player's own group. On success: slot ball and
    // scorer -1, the held bonus is released (0x40c29e) and event 0x3b goes
    // up from the player node — the Match node handles it first
    // (on_bonus_assigned), then the UI. On any rejection: state 4, pending
    // type -1 and event 0x4c.
    void try_assign_bonus_ball(int ball_number, int ball_group);

    // Match dispatcher 0x403f50, case 0x3b (0x40406e): in mode 0
    // (this+0x20 = table+0x88), with `type` in [0, 3) and a simulator
    // (this+0x24), applies assign_special_ball(type) (0x404091); then falls
    // through to case 0x3c.
    void on_bonus_assigned(int type);

    // Match dispatcher 0x403f50, case 0x3c (0x404096): the turn switch that
    // the offer deferred. State 7 runs the opponent-ball tail (0x404133),
    // state 9 the scratch tail (0x4040ba); other states do nothing.
    void on_bonus_declined();

    // Cue update, state 3 (0x40bbf0 -> 0x40c038): the ball under the cursor
    // becomes the candidate when it is not of the player's own group and not
    // group 1 (the cue ball). `ball_number` < 0 means no ball under the
    // cursor. Only a change of candidate writes the pending slot's ball
    // (+0xc) and sends event 0x46 with that slot (argument = slot index).
    // Does nothing without a simulator or outside state 3.
    void hover_bonus_ball(int ball_number, int ball_group);

    // GameScreen event 0xe (0x408ebe -> 0x40c1d0): the dragged joker was
    // dropped. Commits the last hover candidate (+0xc4).
    void drop_bonus_ball();

    // Current player's +0x8c as far as the offer reads it: 0 for every value
    // owned by the cue (see BonusChoiceState), else 2, 3 or 4.
    // `player` < 0 selects the current player.
    [[nodiscard]] int bonus_choice_state(int player = -1) const noexcept {
        return static_cast<int>(bonus_choice_state_[static_cast<std::size_t>(
            player < 0 ? current_ : player)]);
    }
    // Last hover candidate (+0xc4), -1 when none.
    [[nodiscard]] int bonus_hover_candidate() const noexcept {
        return hover_number_[static_cast<std::size_t>(current_)];
    }

    [[nodiscard]] int pending_bonus_type() const noexcept {
        return pending_bonus_type_[static_cast<std::size_t>(current_)];
    }

    // Swap mode between matches (the caller must call new_rack in
    // then to rearm panels and rack, such as FUN_00403c00 + 0x404950).
    void set_mode(MatchMode mode) noexcept { mode_ = mode; }

    [[nodiscard]] MatchMode mode() const noexcept { return mode_; }
    [[nodiscard]] Phase phase() const noexcept { return phase_; }
    [[nodiscard]] int current_player() const noexcept { return current_; }
    [[nodiscard]] PlayerPanel& panel(int player) noexcept {
        return panels_[static_cast<std::size_t>(player)];
    }
    [[nodiscard]] const PlayerPanel& panel(int player) const noexcept {
        return panels_[static_cast<std::size_t>(player)];
    }
    [[nodiscard]] std::array<BonusPocket, kBonusPocketSlots>&
    bonus_pockets() noexcept {
        return bonus_;
    }
    [[nodiscard]] const std::array<BonusPocket, kBonusPocketSlots>&
    bonus_pockets() const noexcept {
        return bonus_;
    }
    [[nodiscard]] bool shot_in_progress() const noexcept {
        return shot_in_progress_;
    }
    [[nodiscard]] int own_pocket() const noexcept { return own_pocket_; }
    [[nodiscard]] int foul_pocket() const noexcept { return foul_pocket_; }

    // Winner by counting the panels: the player who fit the 8 ball
    // with singed pocket (mark_pot special FUN_0040c100). -1 = nobody.
    [[nodiscard]] int winner_by_eight() const noexcept;

    void set_ui_handler(UiHandler handler) { ui_ = std::move(handler); }
    void set_cue_handler(CueHandler handler) { cue_ = std::move(handler); }

    // Handler 0x42 (0x404045): the ball in hand was placed. Sends 0x31 and
    // starts aiming for the current player (+0xe0).
    void on_ball_placed();

private:
    void emit(UiEvent id, int argument);
    void command(int player, CueCommand command, int placement = 0);
    // Foul resolution tails (scratch and opponent ball): offer the bonus
    // when the current player holds one, else switch the turn.
    void resolve_scratch();
    void resolve_foul_pot();
    // The turn switches themselves (0x40465e/0x4040ba and 0x404723/0x404133).
    void switch_turn_after_scratch();
    void switch_turn_after_foul_pot();
    // FUN_00405190: first contact of the white in the shot.
    void on_first_contact(int first_number, int second_number);
    // Missing path of first contact (LAB_00405283).
    void first_contact_foul();
    // Return the ball by number (or nullptr).
    [[nodiscard]] Ball* ball(int number) noexcept;

    MatchMode mode_;
    Simulator* sim_;
    std::array<PlayerPanel, 2> panels_{};
    int current_ = 0;
    Phase phase_ = Phase::NoGame;
    int own_pocket_ = -1;
    int foul_pocket_ = -1;
    std::array<BonusPocket, kBonusPocketSlots> bonus_{};
    // Per-player +0x8c as far as the bonus offer reads it. `Other` stands
    // for every value the cue widget owns (0 at construction 0x40b776,
    // 1 ball in hand, 5..7 aim and stroke); the cue model itself lives in
    // the host's CueControl.
    enum class BonusChoiceState : int {
        Other = 0,
        OfferPending = 2,  // 0x40c170
        PickingBall = 3,   // 0x40c190
        ChoosingType = 4,  // 0x409127 (0x30fb), 0x40c2d1 (failed pick)
    };
    std::array<BonusChoiceState, 2> bonus_choice_state_{};
    std::array<int, 2> pending_bonus_type_{-1, -1};  // player+0xc0
    std::array<int, 2> hover_number_{-1, -1};        // player+0xc4
    std::array<int, 2> hover_group_{0, 0};           // group of that ball
    bool shot_in_progress_ = false;
    UiHandler ui_{};
    CueHandler cue_{};
};

} // namespace poolup::game::rules

#endif // POOLUP_GAME_RULES_H
