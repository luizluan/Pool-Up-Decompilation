// ============================================================================
// Starting rules — port of the original binary routines.
//
// FUN_00404950 @0x404950 — new rack (bonus hunting, groups)
//   handler 0x2f @0x403f75 — shot (cue-ball velocity)
// FUN_00404ac0 @0x404ac0 — 0x37 event (hunted): groups, bonuses,
//                            8-ball, fouls (mode 0 branch)
// FUN_0040280 @0x404280 — end of shot: 8+ called pocket
//                             state resolution (jump table 0x404860,
//                            0 in 0x4045d9 mode branch)
// FUN_0040f2f0 @0x40f2f0 — applies special ball
// FUN_0040c100 @0x40c100 — panel: accountancy (modelled in
//                            PlayerPanel::mark_pot)
// FUN_0040c170/0x40c190/0x40c1d0 — bonus offer, type and ball pick (player)
//   cases 0x3b @0x40406e / 0x3c @0x404096 of 0x403f50 — bonus assignment
//                            and the deferred turn switch
//
// The foul penalty (vtable+0xc8 with 0xfa) is modelled by
// PlayerPanel::add_penalty. Other panel calls (+0xb0, +0xdc, +0xe0, +0x9c)
// drive the cue widget and are not modelled here.
//
// Identifiers in English, comments in Portuguese.
// ============================================================================

#include <poolup/game/rules.h>

#include <cmath>

namespace poolup::game::rules {

Match::Match(MatchMode mode, Simulator* simulator)
    : mode_(mode), sim_(simulator) {}

Ball* Match::ball(int number) noexcept {
    return sim_ != nullptr ? sim_->ball_by_number(number) : nullptr;
}

void Match::emit(UiEvent id, int argument) {
    if (ui_) {
        ui_(static_cast<int>(id), argument);
    }
}

void Match::command(int player, CueCommand command, int placement) {
    // 0x40b980 writes 1 and 0x40b9a0 writes 5 to the player's +0x8c, the
    // field the bonus offer states share.
    if (player >= 0 && player < 2) {
        bonus_choice_state_[static_cast<std::size_t>(player)] = BonusChoiceState::Other;
    }
    if (cue_) {
        cue_(player, command, placement);
    }
}

// --- Handler 0x42 (0x404045): ball in hand placed ----------------------------

void Match::on_ball_placed() {
    emit(UiEvent::Refresh, 0);                      // 0x40404b
    command(current_, CueCommand::BeginAim);        // 0x40405f
}

// --- FUN_00404950: novo rack ------------------------------------------------

void Match::new_rack(Random& rng) {
    if (mode_ == MatchMode::TwoPlayers) {
        // Three distinct 1..6. bonus pockets. The original draws
        // rand()%6+1 and rotate ((v %6 + 1) until not duplicate — loop
        // internal does not consume rand().
        for (int i = 0; i < kBonusPocketSlots; ++i) {
            int value = rng.next() % 6 + 1;
            bool duplicate = false;
            do {
                duplicate = false;
                value = value % 6 + 1;
                for (int j = 0; j < i; ++j) {
                    if (value == bonus_[static_cast<std::size_t>(j)].pocket) {
                        duplicate = true;
                    }
                }
            } while (duplicate);
            bonus_[static_cast<std::size_t>(i)].pocket = value;
        }
        bonus_[0].slot_id = 0;
        bonus_[1].slot_id = 1;
        bonus_[2].slot_id = 2;
        panels_[0] = PlayerPanel{};
        panels_[1] = PlayerPanel{};
    } else if (mode_ == MatchMode::Solo) {
        panels_[0] = PlayerPanel{};
        panels_[1] = PlayerPanel{};
    } else {  // Diamond
        panels_[0].group = static_cast<int>(Group::Diamond);
        panels_[1] = PlayerPanel{};
    }

    // The rack is reconstructed in the simulator (FUN_0040db10).
    if (sim_ != nullptr) {
        sim_->rebuild_rack();
    }

    // this+0x90 = -1 (original timer) and visual calls of
    // panels (+0x80(0), +0xb0(), +0xdc(1)) are not modelled.
    // The counters of the panels are zeroed above: without this, a second
    // Rack would inherit the balls attached to the previous one.
    phase_ = Phase::NoGame;
    own_pocket_ = -1;
    foul_pocket_ = -1;
    shot_in_progress_ = false;
    current_ = 0;
    emit(UiEvent::Refresh, 0);
    // 0x404aa9: the current player places the cue ball behind the head
    // string (placement 1).
    command(current_, CueCommand::BallInHand, 1);
}

// --- handler 0x2f: shot ----------------------------------------------------

bool Match::shoot(float angle, float power) {
    if (sim_ == nullptr) {
        return false;
    }
    // White is the 0 slot of the simulator array (yes+0x14 in the original).
    Ball* cue = sim_->ball_at(0);
    if (cue == nullptr) {
        return false;
    }
    // FUN_00403f75: vel = (-cos(angle)·force, -sin(angle)·force).
    cue->velocity = Vec2{-std::cos(angle) * power, -std::sin(angle) * power};
    // this+0x40 (state) = 0; pocket records = -1; shot in progress.
    phase_ = Phase::ShotRunning;
    own_pocket_ = -1;
    foul_pocket_ = -1;
    shot_in_progress_ = true;
    return true;
}

// --- FUN_00404ac0 (mode 0 branch): hooded ball --------------------------

bool Match::on_pocket(int ball_number) {
    Ball* ball_ptr = ball(ball_number);
    if (ball_ptr == nullptr) {
        return false;
    }
    const int group = ball_ptr->group;
    const int pocket = ball_ptr->pocket;

    // Common emission 0x38 (ball number) used by almost all branches.
    const auto pocketed = [this, ball_ptr]() {
        emit(UiEvent::BallPocketed, ball_ptr->number);
    };

    // --- Mode 0: two players / 8-ball (beginning FUN_00404ac0) --------
    if (mode_ == MatchMode::TwoPlayers) {
        PlayerPanel& panel = panels_[static_cast<std::size_t>(current_)];
        PlayerPanel& other =
            panels_[static_cast<std::size_t>(1 - current_)];

        switch (group) {
        case static_cast<int>(Group::Cue): {
            // Scratch: 2/3 phase fall to 4; phase 4 stays; too many go to 9.
            if (phase_ == Phase::EightBallDown ||
                phase_ == Phase::EightBallCalled) {
                phase_ = Phase::EightBallWrongPocket;
            } else if (phase_ != Phase::EightBallWrongPocket) {
                phase_ = Phase::Scratched;
            }
            pocketed();
            return true;
        }
        case static_cast<int>(Group::Solids):
        case static_cast<int>(Group::Stripes): {
            if (panel.group == 0) {
                // Open table: the first group bound defines the two.
                panel.group = group;
                other.group = 3 - (panel.group != static_cast<int>(Group::Solids));
                panel.mark_pot(group, true);
                other.mark_pot(group, false);
                emit(UiEvent::GroupsAssigned, panels_[0].group);
            } else {
                panel.mark_pot(group, true);
                other.mark_pot(group, false);
            }

            if (panel.group == group) {
                // Ball of the group itself: keep going.
                own_pocket_ = pocket;
                if (phase_ == Phase::ShotRunning) {
                    phase_ = Phase::PottedOwn;
                } else if (phase_ == Phase::Secondary) {
                    phase_ = Phase::PottedOwnAgain;
                }
                // Bonus pocket: the ball fell on one of the three marked pockets?
                if (pocket > 0) {
                    for (int i = 0; i < kBonusPocketSlots; ++i) {
                        BonusPocket& slot = bonus_[static_cast<std::size_t>(i)];
                        if (pocket == slot.pocket) {
                            slot.scorer = current_;
                            // 0x404feb: vtable+0xec (0x40b9f0) keeps the slot
                            // at +0xb4 + slot_id · 4 of the scoring player.
                            if (slot.slot_id >= 0 && slot.slot_id < kBonusPocketSlots) {
                                panel.held_bonus[static_cast<std::size_t>(slot.slot_id)] =
                                    true;
                            }
                            // The original emits 0x3a with the slot pointer;
                            // Here's the index (0.2).
                            emit(UiEvent::BonusPocket, i);
                            slot.pocket = 0;  //  consumes the marked pocket
                            emit(UiEvent::BallPocketed, -ball_ptr->number);
                            return true;
                        }
                    }
                }
                pocketed();
                return true;
            }
            // The opponent's ball: foul — records the pocket and changes the state.
            // 0x404d85: +0xb0 = pocket, then vtable+0xc8(0xfa).
            foul_pocket_ = pocket;
            panel.add_penalty(kFoulPenalty);
            switch (phase_) {
            case Phase::ShotRunning:
            case Phase::PottedOwn:
                phase_ = Phase::PottedOpponent;
                break;
            case Phase::Secondary:
            case Phase::PottedOwnAgain:
                phase_ = Phase::PottedOpponentAgain;
                break;
            case Phase::EightBallDown:
            case Phase::EightBallCalled:
                phase_ = Phase::EightBallWrongPocket;
                break;
            default:
                break;
            }
            emit(UiEvent::OpponentBallPocketed, ball_ptr->number);
            return true;
        }
        case static_cast<int>(Group::Eight): {
            if (panel.called_pocket == pocket) {
                // Singed game right: states 1/3/6 → 3; other → 2.
                if (phase_ == Phase::Secondary ||
                    phase_ == Phase::EightBallCalled ||
                    phase_ == Phase::PottedOwnAgain) {
                    phase_ = Phase::EightBallCalled;
                } else {
                    phase_ = Phase::EightBallDown;
                }
                panel.mark_pot(static_cast<int>(Group::Eight), true);
            } else {
                // Wrong game (or without singing): status 4.
                phase_ = Phase::EightBallWrongPocket;
            }
            pocketed();
            return true;
        }
        default:
            pocketed();
            return true;
        }
    }

    // --- Mode 1: ground (brade 0x404ac0, single panel) ------------------------
    if (mode_ == MatchMode::Solo) {
        // The solo mode only uses panel A and never changes the player at a time.
        PlayerPanel& panel = panels_[0];

        switch (group) {
        case static_cast<int>(Group::Cue): {
            // Shared switchD_00404df1_caseD_1: panel A + phase.
            // Phases 2/3 (end of departure) and 4 (8 in the wrong pocket) remain;
            // the others saw 9 (scratch). 0x3f here: the passage
            // It happens at the end of the shot.
            panel.add_penalty(kFoulPenalty);  // 0x404ba5: panel A vtable+0xc8(0xfa)
            if (phase_ != Phase::EightBallDown &&
                phase_ != Phase::EightBallCalled &&
                phase_ != Phase::EightBallWrongPocket) {
                phase_ = Phase::Scratched;
            }
            pocketed();
            return true;
        }
        case static_cast<int>(Group::Solids):
        case static_cast<int>(Group::Stripes): {
            if (panel.group == 0) {
                // Open table: first group bound defines the group.
                panel.group = group;
                panel.mark_pot(group, true);
                emit(UiEvent::GroupsAssigned, panels_[0].group);
            } else {
                panel.mark_pot(group, true);
            }

            if (panel.group == group) {
                own_pocket_ = pocket;
                if (phase_ == Phase::ShotRunning) {
                    phase_ = Phase::PottedOwn;
                } else if (phase_ == Phase::Secondary) {
                    phase_ = Phase::PottedOwnAgain;
                }
                // Removal of a ball from the opposite group still rolling
                // (FUN_0040f150 with respot = 0, called 0x404ac0): smooth
                // sweep the stripes (9..15) and vice versa (1.7).
                if (sim_ != nullptr) {
                    const bool owns_solids =
                        panel.group == static_cast<int>(Group::Solids);
                    const int first = owns_solids ? 9 : 1;
                    const int last = owns_solids ? 16 : 8;
                    for (int number = first; number < last; ++number) {
                        Ball* other_ball = sim_->ball_by_number(number);
                        if (other_ball != nullptr &&
                            other_ball->state ==
                                static_cast<int>(
                                    physics::BallState::Rolling)) {
                            sim_->pot_ball(number, false);
                            break;
                        }
                    }
                }
                pocketed();
                return true;
            }

            // Ball of the opposite group: foul.
            // 0x405023: +0xb0 = pocket, then vtable+0xc8(0xfa).
            foul_pocket_ = pocket;
            panel.add_penalty(kFoulPenalty);
            switch (phase_) {
            case Phase::ShotRunning:
            case Phase::PottedOwn:
                phase_ = Phase::PottedOpponent;
                break;
            case Phase::Secondary:
            case Phase::PottedOwnAgain:
                phase_ = Phase::PottedOpponentAgain;
                break;
            case Phase::EightBallDown:
            case Phase::EightBallCalled:
                phase_ = Phase::EightBallWrongPocket;
                break;
            default:
                break;
            }
            emit(UiEvent::OpponentBallPocketed, ball_ptr->number);
            return true;
        }
        case static_cast<int>(Group::Eight): {
            if (panel.called_pocket == pocket) {
                if (phase_ == Phase::Secondary ||
                    phase_ == Phase::EightBallCalled ||
                    phase_ == Phase::PottedOwnAgain) {
                    phase_ = Phase::EightBallCalled;
                } else {
                    phase_ = Phase::EightBallDown;
                }
                panel.mark_pot(static_cast<int>(Group::Eight), true);
            } else {
                phase_ = Phase::EightBallWrongPocket;
            }
            pocketed();
            return true;
        }
        default:
            pocketed();
            return true;
        }
    }

    // --- Mode 2: diamond / 10 balls (0x4043af branch of on_pocket) ----------
    PlayerPanel& panel = panels_[0];
    switch (group) {
    case static_cast<int>(Group::Cue): {
        // panel A +0xc8(0xfa), 0x3f event with the player in turn and phase 9
        // (unless the match has already ended in phase 2).
        panel.add_penalty(kFoulPenalty);  // 0x404b53
        emit(UiEvent::TurnPassed, current_);
        if (phase_ != Phase::EightBallDown) {
            phase_ = Phase::Scratched;
        }
        pocketed();
        return true;
    }
    case static_cast<int>(Group::Diamond): {
        if (phase_ == Phase::ShotRunning) {
            phase_ = Phase::PottedOwn;
        }
        panel.mark_pot(static_cast<int>(Group::Diamond), true);
        // Panel +0xa8(0) reads "potted": 9 diamond balls = end of match.
        if (panel.potted == 9) {
            phase_ = Phase::EightBallDown;
        }
        pocketed();
        return true;
    }
    default:
        pocketed();
        return true;
    }
}

void Match::on_collision(int packed_numbers) {
    // Handler 0x35 (0x403ffe): first unpack (first, second) and
    // applies the first contact rule (FUN_00405190); then passes
    // for application (audible effect of collision).
    const int first = packed_numbers >> 8;
    const int second = packed_numbers & 0xff;
    on_first_contact(first, second);
    if (ui_) {
        ui_(0x35, packed_numbers);
    }
}

// --- FUN_00405190: first contact of white --------------------------------

void Match::on_first_contact(int first_number, int second_number) {
    // It only matters when the first pair is white (number 0).
    if (first_number != 0) {
        return;
    }
    if (mode_ == MatchMode::Diamond) {
        return;  //  rhombus does not use this rule (0x4051a3)
    }
    Ball* hit = ball(second_number);
    if (hit == nullptr) {
        return;
    }
    PlayerPanel& panel = panels_[static_cast<std::size_t>(current_)];

    if (hit->group == static_cast<int>(Group::Eight)) {
        // At 8: Cool only with called pocket and in the 0/1. phase
        if (panel.called_pocket < 1 || static_cast<int>(phase_) < 0 ||
            static_cast<int>(phase_) > 1) {
            first_contact_foul();
            return;
        }
    } else if (panel.group != 0 &&
               panel.group != hit->group) {
        // Table already assigned and the first ball played is from the other group: foul.
        first_contact_foul();
        return;
    }

    // First legal contact: progresses phase (0→1, 2→3, 5→6, 7→8).
    switch (phase_) {
    case Phase::ShotRunning:
        phase_ = Phase::Secondary;
        break;
    case Phase::EightBallDown:
        phase_ = Phase::EightBallCalled;
        break;
    case Phase::PottedOwn:
        phase_ = Phase::PottedOwnAgain;
        break;
    case Phase::PottedOpponent:
        phase_ = Phase::PottedOpponentAgain;
        break;
    default:
        break;
    }
}

// LAB_00405283: Missing on first contact.
void Match::first_contact_foul() {
    PlayerPanel& panel = panels_[static_cast<std::size_t>(current_)];
    switch (phase_) {
    case Phase::ShotRunning:
    case Phase::PottedOwn:
    case Phase::PottedOpponent:
        panel.add_penalty(kFoulPenalty);  // 0x4052d6
        emit(UiEvent::TurnPassed, current_);
        // Mode 0 saves 9 (scratch); mode 1 saves 8.
        phase_ = mode_ == MatchMode::TwoPlayers ? Phase::Scratched
                                                : Phase::PottedOpponentAgain;
        return;
    case Phase::EightBallDown:
        panel.add_penalty(kFoulPenalty);  // 0x405299
        emit(UiEvent::TurnPassed, current_);
        phase_ = Phase::EightBallWrongPocket;
        return;
    default:
        return;  // 1/3/6/8/9 phases: the fault has already been noted or is irrelevant
    }
}

// --- FUN_0040f2f0: bola especial ---------------------------------------------

void Match::assign_special_ball(int slot_index) {
    if (slot_index < 0 || slot_index >= kBonusPocketSlots) {
        return;
    }
    const BonusPocket& slot = bonus_[static_cast<std::size_t>(slot_index)];
    // param_1[3] = ball number (1.15); param_1[0] = type (slot_id).
    if (slot.ball < 1 || slot.ball > 15) {
        return;
    }
    Ball* target = ball(slot.ball);
    if (target == nullptr) {
        return;
    }
    switch (slot.slot_id) {
    case 0:
        target->state = static_cast<int>(physics::BallState::SpecialPot);
        break;
    case 1:
        target->state = static_cast<int>(physics::BallState::Magnetic);
        break;
    case 2:
        target->state = static_cast<int>(physics::BallState::Impulse);
        break;
    default:
        break;
    }
}

// --- FUN_0040c170 (player vtable+0xf0): opens the bonus offer -----------------

void Match::begin_bonus_choice() {
    bonus_choice_state_[static_cast<std::size_t>(current_)] =
        BonusChoiceState::OfferPending;   // vtable+0xd4(2)
    emit(UiEvent::BeginBonusChoice, 0);   // 0x4d
}

// --- GameScreen event 0x15, button 0x30fb (0x409112): accept the offer --------

bool Match::accept_bonus_offer() {
    BonusChoiceState& state = bonus_choice_state_[static_cast<std::size_t>(current_)];
    if (state != BonusChoiceState::OfferPending) {  // 0x40911c
        return false;
    }
    state = BonusChoiceState::ChoosingType;  // 0x409127: vtable+0xd4(4)
    return true;
}

// --- GameScreen event 0x15, button 0x30fc (0x409166): decline the offer -------

bool Match::decline_bonus_offer() {
    if (bonus_choice_state_[static_cast<std::size_t>(current_)] !=
        BonusChoiceState::OfferPending) {  // 0x409170
        return false;
    }
    // 0x409184: table+0x68 vtable+0x20 (0x403f50) with event 0x3c.
    on_bonus_declined();
    return true;
}

// --- FUN_0040c190: records the chosen bonus type -----------------------------

bool Match::choose_bonus_type(int type) {
    BonusChoiceState& state = bonus_choice_state_[static_cast<std::size_t>(current_)];
    if (state != BonusChoiceState::ChoosingType) {  // 0x40c19c
        return false;
    }
    if (type < 0 || type >= kBonusPocketSlots) {
        return false;
    }
    state = BonusChoiceState::PickingBall;  // vtable+0xd4(3)
    pending_bonus_type_[static_cast<std::size_t>(current_)] = type;  // +0xc0
    // +0xc4 = -1: the last hovered candidate of the state-3 hover (0x40c038).
    hover_number_[static_cast<std::size_t>(current_)] = -1;
    hover_group_[static_cast<std::size_t>(current_)] = 0;
    return true;
}

// --- FUN_0040c038: cue update, state 3 (hover preview) -----------------------

void Match::hover_bonus_ball(int ball_number, int ball_group) {
    const auto index = static_cast<std::size_t>(current_);
    if (bonus_choice_state_[index] != BonusChoiceState::PickingBall ||
        sim_ == nullptr) {  // 0x40c056: +0x88
        return;
    }
    int candidate = -1;  // 0x40c06f: edi = -1
    if (ball_number >= 0 && ball_group != panels_[index].group &&  // 0x40c083
        ball_group != 1) {                                         // 0x40c087
        candidate = ball_number;                                   // 0x40c08d
    }
    if (candidate == hover_number_[index]) {  // 0x40c090
        return;
    }
    const int type = pending_bonus_type_[index];
    if (type < 0 || type >= kBonusPocketSlots) {  // 0x40c0a0..0x40c0a5
        return;
    }
    bonus_[static_cast<std::size_t>(type)].ball = candidate;  // 0x40c0b0
    emit(UiEvent::BonusBallHover, type);                      // 0x40c0c9: 0x46
    hover_number_[index] = candidate;                         // 0x40c0cc
    hover_group_[index] = candidate >= 0 ? ball_group : 0;
}

void Match::drop_bonus_ball() {
    const auto index = static_cast<std::size_t>(current_);
    try_assign_bonus_ball(hover_number_[index], hover_group_[index]);  // 0x40c1d0
}

// --- FUN_0040c1d0: commits the picked ball -----------------------------------

void Match::try_assign_bonus_ball(int ball_number, int ball_group) {
    const int player = current_;
    const auto index = static_cast<std::size_t>(player);
    PlayerPanel& panel = panels_[index];
    int& pending = pending_bonus_type_[index];
    const auto fail = [this, index, &pending]() {
        pending = -1;                                                  // 0x40c2c7
        bonus_choice_state_[index] = BonusChoiceState::ChoosingType;   // 0x40c2d1
        emit(UiEvent::CancelBonusChoice, 0);                           // 0x4c
    };
    if (bonus_choice_state_[index] != BonusChoiceState::PickingBall) {  // 0x40c1dd
        fail();
        return;
    }
    if (pending < 0 || pending >= kBonusPocketSlots) {  // 0x40c1ec
        fail();
        return;
    }
    const int type = pending;
    // 0x40c1fd: the player's held pointer +0xb4[type] must be set.
    if (!panel.held_bonus[static_cast<std::size_t>(type)]) {
        fail();
        return;
    }
    if (sim_ == nullptr) {  // 0x40c214: +0x88 simulator
        fail();
        return;
    }
    if (ball_number <= 0) {  // 0x40c251/0x40c258: no ball found, or the cue ball
        fail();
        return;
    }
    if (ball_group == panel.group) {  // 0x40c268: not a ball of the player's own group
        fail();
        return;
    }
    // The held pointer addresses the table slot whose slot_id is `type`;
    // new_rack (0x404950) keeps slot_id equal to the index.
    BonusPocket& slot = bonus_[static_cast<std::size_t>(type)];
    slot.ball = ball_number;  // 0x40c282: +0xc
    slot.scorer = -1;         // 0x40c292: +0x8
    panel.held_bonus[static_cast<std::size_t>(type)] = false;  // 0x40c29e
    // 0x40c2b4: event 0x3b goes up from the player node (+0x4c). Its parent
    // is the table node (+0x68, linked by 0x42afe0), whose dispatcher
    // handles it first (case 0x40406e) and returns 0; the GameScreen then
    // consumes it (0x408d1d: sound 11 and panel refresh).
    on_bonus_assigned(type);
    emit(UiEvent::AssignSpecialBall, type);
    pending = -1;  // 0x40c2b7, after the event; the state stays 3
}

// --- Dispatcher 0x403f50, case 0x3b (0x40406e) ---------------------------------

void Match::on_bonus_assigned(int type) {
    if (mode_ == MatchMode::TwoPlayers && type >= 0 && type < kBonusPocketSlots &&
        sim_ != nullptr) {
        assign_special_ball(type);  // 0x404091: this+0x4c + type·16
    }
    on_bonus_declined();  // falls through to 0x404096
}

// --- Dispatcher 0x403f50, case 0x3c (0x404096) ---------------------------------

void Match::on_bonus_declined() {
    switch (phase_) {
    case Phase::PottedOpponent:  // 0x4040a8: state 7 -> 0x404133
        switch_turn_after_foul_pot();
        break;
    case Phase::Scratched:  // state 9 -> 0x4040ba
        switch_turn_after_scratch();
        break;
    default:
        break;  // 0x404185
    }
}

// --- FUN_0040280 (mode 0 branch): end of stroke --------------------------------

void Match::on_shot_ended() {
    shot_in_progress_ = false;  // this+0x94 = 0 (0x40428e)

    // Part 1 — Songd ball pocket 8 (0x4042a3..0x404391).
    // (mode 2) has no ball 8: the original deviates in 0x4042aa.
    if (mode_ != MatchMode::Diamond) {
        PlayerPanel& panel = panels_[static_cast<std::size_t>(current_)];
        if (panel.potted == 7 && panel.called_pocket < 1) {
            int called = 1;
            if (own_pocket_ > 0) {
                called = (own_pocket_ + 2) % 6 + 1;
                if (mode_ == MatchMode::TwoPlayers) {
                    const PlayerPanel& other =
                        panels_[static_cast<std::size_t>(1 - current_)];
                    if (other.called_pocket == called) {
                        called = own_pocket_;
                    }
                }
            }
            panel.called_pocket = called;
        }
        if (mode_ == MatchMode::TwoPlayers) {
            PlayerPanel& other = panels_[static_cast<std::size_t>(1 - current_)];
            if (other.potted == 7 && other.called_pocket < 1) {
                int called = 1;
                if (foul_pocket_ > 0) {
                    called = (foul_pocket_ + 2) % 6 + 1;
                    if (panel.called_pocket == called) {
                        called = foul_pocket_;
                    }
                }
                other.called_pocket = called;
            }
        }
    }

    // White Respot (0x40455a/0x4046c1): pocket 0 and state 2.
    const auto respot_cue = [this]() {
        if (sim_ == nullptr) {
            return;
        }
        Ball* cue = sim_->ball_at(0);
        if (cue != nullptr) {
            cue->pocket = 0;
            cue->state = static_cast<int>(physics::BallState::Rolling);
        }
    };

    if (mode_ == MatchMode::Solo) {
        // Mode 1 path (0x404459, jump table 0x404838).
        switch (phase_) {
        case Phase::ShotRunning:
            // 0x40449b: Pass the turn, phase 7 and update the panel.
            panels_[static_cast<std::size_t>(current_)].add_penalty(kFoulPenalty);
            emit(UiEvent::TurnPassed, current_);
            phase_ = Phase::PottedOpponent;
            emit(UiEvent::Refresh, 0);
            command(0, CueCommand::BeginAim);  // 0x404510
            break;
        case Phase::Secondary:
        case Phase::PottedOpponent:
        case Phase::PottedOpponentAgain:
            // 0x4044cc: Phase 7 + Panel update (without changing the turn).
            phase_ = Phase::PottedOpponent;
            emit(UiEvent::Refresh, 0);
            command(0, CueCommand::BeginAim);  // 0x404510
            break;
        case Phase::EightBallDown:
        case Phase::EightBallCalled:
            // 0x4045b7: End of departure; the argument is 0 in ground mode.
            emit(UiEvent::GameOver, 0);
            break;
        case Phase::EightBallWrongPocket:
            // 0x40446f: message from 8 in the wrong pocket.
            emit(UiEvent::Message, current_);
            break;
        case Phase::PottedOwn:
        case Phase::PottedOwnAgain:
            // 0x404582: Continue at a time.
            emit(UiEvent::OwnBallPocketed, 0);
            emit(UiEvent::Refresh, 0);
            command(0, CueCommand::BeginAim);  // 0x4045ac
            break;
        case Phase::Scratched:
            // 0x40451b: missing, white respot and panel update.
            emit(UiEvent::AfterFoulSwitch, 0);
            command(0, CueCommand::BallInHand, 2);  // 0x404554
            respot_cue();
            break;
        default:
            break;
        }
        return;
    }

    if (mode_ == MatchMode::Diamond) {
        // Mode 2 path (0x4043af + 0x40482c byte table).
        switch (phase_) {
        case Phase::ShotRunning:
        case Phase::PottedOwn:
            // Phases 0/5 → 0x404411: continue playing (0x40 + 0x31).
            emit(UiEvent::OwnBallPocketed, current_);
            emit(UiEvent::Refresh, 0);
            command(0, CueCommand::BeginAim);  // 0x404591 → 0x4045ac
            break;
        case Phase::EightBallDown:
            // Phase 2 → 0x40442b: End of diamond departure (event 0x4a).
            emit(UiEvent::DiamondGameOver, current_);
            break;
        case Phase::Scratched:
            // Phase 9 → 0x4043cd: 0x44, white respot.
            emit(UiEvent::AfterFoulSwitch, 0);
            command(0, CueCommand::BallInHand, 2);  // 0x404406
            respot_cue();
            break;
        default:
            // Fases 1/3/4/6/7/8 → 0x404814 (nada).
            break;
        }
        return;
    }

    // Part 2 — state resolution (jump table 0x404860 mode 0).
    switch (phase_) {
    case Phase::ShotRunning: {
        // Status 0 → 0x4045ef: Nothing hooded — pass the time. The original
        // It emits 0x3f, records state 9 and follows the common tail of the scratch.
        panels_[static_cast<std::size_t>(current_)].add_penalty(kFoulPenalty);
        emit(UiEvent::TurnPassed, current_);
        phase_ = Phase::Scratched;
        resolve_scratch();
        break;
    }
    case Phase::Secondary:
    case Phase::PottedOpponent:
    case Phase::PottedOpponentAgain: {
        // 1/7/8 states → 0x4046e9: foul per opponent's ball.
        phase_ = Phase::PottedOpponent;
        resolve_foul_pot();
        break;
    }
    case Phase::EightBallDown:
    case Phase::EightBallCalled: {
        // 2/3 States → 0x4047e0: match terminated.
        phase_ = Phase::EightBallDown;
        emit(UiEvent::GameOver, current_);
        break;
    }
    case Phase::EightBallWrongPocket: {
        // Status 4 → 0x404483: message and nothing else.
        emit(UiEvent::Message, current_);
        break;
    }
    case Phase::PottedOwn:
    case Phase::PottedOwnAgain: {
        // 5/6 States → 0x404799: it has encapsulated its own — it continues at a time.
        phase_ = Phase::PottedOwn;
        emit(UiEvent::OwnBallPocketed, 0);
        emit(UiEvent::Refresh, 0);
        command(current_, CueCommand::BeginAim);  // 0x4047d5
        break;
    }
    case Phase::Scratched: {
        // Status 9 → 0x404620: scratch (cue ball fell off).
        resolve_scratch();
        break;
    }
    default:
        break;  // 0x404814 — states outside 0.9 (includes -1)
    }
}

// Common scratch tail (0x404630..0x4046e8): a held bonus (player
// vtable+0xe8 = 0x40b9d0 != 0) opens the bonus offer (+0xf0 = 0x40c170 at
// 0x40478e) and defers the switch to event 0x3b/0x3c (on_bonus_declined).
void Match::resolve_scratch() {
    if (panels_[static_cast<std::size_t>(current_)].held_bonus_count() != 0) {  // 0x404647
        begin_bonus_choice();
        return;
    }
    switch_turn_after_scratch();
}

// Scratch switch: 0x40465e..0x4046e8, repeated in case 0x3c at 0x4040ba.
void Match::switch_turn_after_scratch() {
    current_ = 1 - current_;
    emit(UiEvent::PlayerChanged, current_);
    emit(UiEvent::AfterFoulSwitch, 0);
    // 0x4046bb: the new player has the ball in hand on the whole table.
    command(current_, CueCommand::BallInHand, 0);
    // White Respot (0x4046c1): pocket = 0 and state = 2.
    if (sim_ != nullptr) {
        Ball* cue = sim_->ball_at(0);
        if (cue != nullptr) {
            cue->pocket = 0;
            cue->state = static_cast<int>(physics::BallState::Rolling);
        }
    }
}

// Opponent-ball tail (0x4046f9..0x40478d): same bonus check (0x404710).
void Match::resolve_foul_pot() {
    if (panels_[static_cast<std::size_t>(current_)].held_bonus_count() != 0) {
        begin_bonus_choice();  // 0x40478e
        return;
    }
    switch_turn_after_foul_pot();
}

// Opponent-ball switch: 0x404723..0x40478d, repeated in case 0x3c at 0x404133.
void Match::switch_turn_after_foul_pot() {
    current_ = 1 - current_;
    emit(UiEvent::PlayerChanged, current_);
    emit(UiEvent::Refresh, 0);
    command(current_, CueCommand::BeginAim);  // 0x404783
}

int Match::winner_by_eight() const noexcept {
    // The diamond has no ball 8: the end of the match comes by the event 0x4a
    // (panel with 9 rhombus balls).
    if (mode_ == MatchMode::Diamond) {
        return -1;
    }
    // FUN_0040c100: the 8th ball only enters the score with a called pocket
    // (mark_pot with group 4). The panel that counted it won.
    for (int player = 0; player < 2; ++player) {
        const PlayerPanel& panel =
            panels_[static_cast<std::size_t>(player)];
        if (panel.potted >= 8) {
            return player;
        }
    }
    return -1;
}

} // namespace poolup::game::rules
