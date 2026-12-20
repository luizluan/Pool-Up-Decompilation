#include <poolup/game/game_panel.h>

#include <algorithm>

namespace poolup::game::panel {

namespace {

// Tables of the game screen (.rdata 0x451b54..0x451bbe), indexed by player.
constexpr std::array<std::uint16_t, 2> kNameBitmaps{0x13ba, 0x13bb};  // 0x451b54
constexpr std::array<int, 2> kScoreX{0x163, 0xdb};    // 0x451b58, widget 0x30f3
constexpr std::array<int, 2> kShotsX{0x1a7, 0x121};   // 0x451b60, widget 0x30f4
constexpr std::array<int, 2> kPointsX{0x168, 0xe1};   // 0x451b68, widget 0x30f5
constexpr int kSmallNumbersY = 0x18c;                 // 0x409602, 0x409649
constexpr int kPointsY = 0x1b6;                       // 0x409690
constexpr std::array<int, 2> kGroupX{0xff, 0x181};    // 0x451b70
constexpr std::array<int, 2> kGroupY{0x19a, 0x19a};   // 0x451b78
// Bonus markers: index slot + player · 3 (0x451b80, 0x451b98).
constexpr std::array<int, 6> kBonusX{0xd5, 0xfa, 0x111, 0x157, 0x17c, 0x193};
constexpr std::array<int, 6> kBonusY{0x18a, 0x16d, 0x190, 0x18a, 0x16d, 0x190};
constexpr int kBonusLayerBase = 0x10;
constexpr int kDigitWidth = 14;  // 5005 is 14 × 130, split in 10 frames

// Game over messages of event 0x41 (0x40895e).
// Chosen by the event argument and by the group of panel (1 - argument).
constexpr std::uint16_t kGameOverArg1Group2 = 0x139c;
constexpr std::uint16_t kGameOverArg1Other = 0x139d;
constexpr std::uint16_t kGameOverArg0Group2 = 0x139e;
constexpr std::uint16_t kGameOverArg0Other = 0x139f;

} // namespace

int counter_step(int difference) noexcept {
    const bool negative = difference < 0;
    int rest = negative ? -difference : difference;
    int step = 0;
    if (rest > 9999999) {
        step = 10000000;
        rest %= 10000000;
    }
    for (int place = 1000000; place >= 10; place /= 10) {
        if (rest > place - 1) {
            step += place;
            rest %= place;
        }
    }
    if (rest > 0) {
        step += 1;
    }
    return negative ? -step : step;
}

NumberWidget::NumberWidget(int x, int y, int layer, int digits,
                           std::uint32_t interval_ms, std::uint32_t now_ms)
    : x_(x),
      y_(y),
      layer_(layer),
      digits_(digits > 9 ? 10 : digits),
      interval_(interval_ms),
      last_(now_ms) {}

bool NumberWidget::set_value(int value, bool immediate) {
    const int clamped = value < 0 ? 0 : value;
    if (target_ == clamped) {
        return false;
    }
    target_ = clamped;
    // The panel widgets are built with +0xbc = 1, so only `immediate`
    // skips the count-up.
    if (immediate) {
        shown_ = clamped;
        render();
    }
    return true;
}

void NumberWidget::tick(std::uint32_t now_ms) {
    // 0x417360, real-time branch (+0xbd): signed difference of the clock.
    if (static_cast<std::int32_t>(now_ms - last_) <
        static_cast<std::int32_t>(interval_)) {
        return;
    }
    last_ = now_ms;
    const int step = counter_step(target_ - shown_);
    if (shown_ < target_) {
        const int next = shown_ + step;
        shown_ = next < target_ ? next : target_;
    } else if (target_ < shown_) {
        const int next = shown_ + step;
        shown_ = target_ < next ? next : target_;
    }
    render();
}

void NumberWidget::render() {
    // 0x416db0: compare every digit, right to left, with the last painted
    // value. A changed digit restarts its bounce at 1; an unchanged digit
    // with a running bounce advances it modulo 6.
    const int current = shown_;
    int shown = shown_;
    int drawn = drawn_;
    for (int i = digits_ - 1; i >= 0; --i) {
        int& bounce = bounce_[static_cast<std::size_t>(i)];
        if (shown % 10 == drawn % 10) {
            if (bounce != 0) {
                bounce = (bounce + 1) % 6;
            }
        } else {
            bounce = 1;
        }
        shown /= 10;
        drawn /= 10;
    }
    drawn_ = current;
}

NumberWidget::Digit NumberWidget::digit(int index) const noexcept {
    // 0x417070: digit `index` from the left of +0xa4, frame clamped to
    // 0..9, cell at x + 14 · index, shifted down by the bounce table.
    int value = shown_;
    for (int i = digits_ - 1; i > index; --i) {
        value /= 10;
    }
    int frame = value % 10;
    frame = std::clamp(frame, 0, kDigitFrames - 1);
    Digit out;
    out.value = frame;
    out.x = x_ + kDigitWidth * index;
    out.y_offset = kBounceOffsets[static_cast<std::size_t>(
        bounce_[static_cast<std::size_t>(index)])];
    return out;
}

GamePanel::GamePanel(std::uint32_t now_ms)
    // 0x407d0a..0x407e3b: 0x416b80(id, id, 5005, x, y, layer, digits,
    // 1, 1, 0x32) with the player-0 coordinates.
    : numbers_{NumberWidget{kScoreX[0], kSmallNumbersY, 8, 1, 0x32, now_ms},
               NumberWidget{kShotsX[0], kSmallNumbersY, 9, 2, 0x32, now_ms},
               NumberWidget{kPointsX[0], kPointsY, 0xa, 5, 0x32, now_ms}} {}

void GamePanel::show_message(std::uint16_t bitmap, int priority,
                             std::uint32_t now_ms) {
    if (message_priority_ <= priority ||
        static_cast<std::int32_t>(now_ms - message_time_) >
            static_cast<std::int32_t>(kMessageHoldMs)) {
        message_priority_ = priority;
        message_ = bitmap;
        message_time_ = now_ms;
    }
}

int GamePanel::points_for(rules::Match& match, int player,
                          std::uint32_t now_ms) const {
    if (player < 0) {
        player = match.current_player();
    }
    if (player > 1) {
        return 0;
    }
    rules::PlayerPanel& panel = match.panel(player);
    if (match.mode() == rules::MatchMode::Diamond && clock_start_) {
        // 0x4050f0, mode 2: ftol(points - elapsed * 11.111 * 0.001) where
        // points = vtable+0xbc(0) (no accuracy recompute) and elapsed is the
        // running clock minus the start (+0x98). The pauses (+0xe8) do not
        // run here: the host clock stops while paused.
        const auto elapsed = static_cast<std::int32_t>(now_ms - *clock_start_);
        const float lost = static_cast<float>(
            static_cast<double>(elapsed) * 11.11111f * 0.001f);
        return static_cast<int>(
            static_cast<double>(panel.points(false)) - static_cast<double>(lost));
    }
    return panel.points(true);  // 0x4050f0
}

void GamePanel::refresh(rules::Match& match, bool name, bool numbers,
                        bool group, bool bonus, int player, bool immediate,
                        std::uint32_t now_ms) {
    // Called pocket (0x4094f9): the table widget is told the current
    // player's +0xa8 (0x410630, not ported) and a positive value shows
    // message 0x13a1.
    if (match.panel(match.current_player()).called_pocket > 0) {
        show_message(kMessageCalledPocket, 2, now_ms);
    }
    if (player < 0) {
        player = match.current_player();
    }
    if (player > 1) {
        return;
    }
    const auto p = static_cast<std::size_t>(player);
    if (name) {
        name_ = kNameBitmaps[p];
    }
    rules::PlayerPanel& panel = match.panel(player);
    if (numbers) {
        numbers_[0].move_to(kScoreX[p], kSmallNumbersY);
        (void)numbers_[0].set_value(panel.score, false);   // vtable+0xa8(1)
        numbers_[1].move_to(kShotsX[p], kSmallNumbersY);
        (void)numbers_[1].set_value(panel.shots, false);   // vtable+0xac
        numbers_[2].move_to(kPointsX[p], kPointsY);
        (void)numbers_[2].set_value(points_for(match, player, now_ms), immediate);
    }
    if (group && panel.group != 0) {
        group_ = PlacedBitmap{panel.group == 2 ? kGroupSolids : kGroupStripes,
                              kGroupX[p], kGroupY[p], kGroupLayer};
    }
    if (bonus) {
        // 0x4097a2: hides the hover marker 0x30fe (and 0x30fd), then rebuilds
        // 0x30f6..0x30f8.
        hover_marker_.reset();
        drag_id_ = 0;
        // 0x40983f..0x409861: the player in state 3 or 4 gets buttons
        // (0x42b570) instead of the static bitmaps (0x41af70).
        const int state = match.bonus_choice_state(player);
        const bool buttons = state == 3 || state == 4;
        for (int i = 0; i < 3; ++i) {
            const auto slot = static_cast<std::size_t>(i);
            auto& marker = bonus_[slot];
            marker.reset();
            bonus_button_[slot] = false;
            if (!panel.held_bonus[slot]) {
                continue;
            }
            const auto at = static_cast<std::size_t>(i + player * 3);
            marker = PlacedBitmap{kJokerUpBitmaps[slot], kBonusX[at],
                                  kBonusY[at], i + kBonusLayerBase};
            bonus_button_[slot] = buttons;
        }
    }
}

void GamePanel::show_pocketed(rules::Match& match, int ball, bool foul,
                              bool ball_exists, std::uint32_t now_ms) {
    if (ball < 0) {
        ball = -ball;  // ball potted in a bonus pocket (sound 7)
    }
    if (ball <= 0x10) {
        std::uint16_t message = kMessageBallPocketed;
        if (ball == 0) {
            message = kMessageCueBall;
        } else if (ball == 8) {
            message = kMessageEightBall;
        } else if (foul) {
            message = kMessageFoul;
        }
        show_message(message, 2, now_ms);
        // 0x409a73..0x409aec: drop 0x30e9, shift 0x30e5..0x30e8 by -25 px
        // and renumber them one up.
        for (int i = kPocketRowLength - 1; i > 0; --i) {
            auto& to = pocket_row_[static_cast<std::size_t>(i)];
            to = pocket_row_[static_cast<std::size_t>(i - 1)];
            if (to) {
                to->x += kPocketRowStep;
            }
        }
        pocket_row_[0].reset();
        if (ball_exists) {
            pocket_row_[0] = PlacedBitmap{
                static_cast<std::uint16_t>(kBallIconBase + ball), kPocketRowX,
                kPocketRowY, kPocketRowLayer};
        }
    }
    refresh(match, false, true, false, false, -1, false, now_ms);
}

void GamePanel::on_event(rules::Match& match, int event, int argument,
                         bool ball_exists, std::uint32_t now_ms) {
    using rules::UiEvent;
    switch (event) {
    case 0x2f:  // 0x408770: stroke fired
        refresh(match, false, true, false, false, -1, false, now_ms);
        break;
    case static_cast<int>(UiEvent::Refresh):  // 0x4085ea
    case static_cast<int>(UiEvent::AssignSpecialBall):  // 0x408d1d
    case static_cast<int>(UiEvent::AfterFoulSwitch):  // 0x408706
        refresh(match, true, true, true, true, -1, false, now_ms);
        break;
    case static_cast<int>(UiEvent::BallPocketed):  // 0x40872f
        show_pocketed(match, argument, false, ball_exists, now_ms);
        break;
    case static_cast<int>(UiEvent::OpponentBallPocketed):  // 0x408745
        show_pocketed(match, argument, true, ball_exists, now_ms);
        break;
    case static_cast<int>(UiEvent::BonusPocket):
        show_message(kMessageBonus, 2, now_ms);
        refresh(match, false, false, true, true, -1, false, now_ms);
        break;
    case static_cast<int>(UiEvent::GroupsAssigned):
        refresh(match, false, false, true, false, -1, false, now_ms);
        break;
    case static_cast<int>(UiEvent::Message):  // 0x4088fd
        show_message(kMessageWrongPocket, 3, now_ms);
        refresh(match, true, true, true, true, -1, false, now_ms);
        break;
    case static_cast<int>(UiEvent::TurnPassed):  // 0x408939
        show_message(kMessageFoul, 2, now_ms);
        break;
    case static_cast<int>(UiEvent::GameOver): {  // 0x40895e
        refresh(match, true, true, true, true, -1, false, now_ms);
        if (match.mode() == rules::MatchMode::TwoPlayers && argument >= 0 &&
            argument <= 1) {
            // 0x408a11: panel at table + (0x28 - argument) · 4.
            const bool group2 = match.panel(1 - argument).group == 2;
            const std::uint16_t message =
                argument == 0 ? (group2 ? kGameOverArg0Group2 : kGameOverArg0Other)
                              : (group2 ? kGameOverArg1Group2 : kGameOverArg1Other);
            show_message(message, 3, now_ms);
        }
        break;
    }
    case static_cast<int>(UiEvent::PlayerChanged):  // 0x408d0e
        refresh(match, true, true, true, true, argument, true, now_ms);
        break;
    case static_cast<int>(UiEvent::CancelBonusChoice):  // 0x408f04
        refresh(match, true, true, true, true, -1, false, now_ms);
        break;
    case static_cast<int>(UiEvent::BeginBonusChoice):  // 0x40879a
        // Bitmap 0x30fa and the buttons 0x30fb / 0x30fc, then vtable+0x20.
        offer_open_ = true;
        accept_button_ = ButtonState{};
        accept_button_.set_bitmaps(kOfferAcceptBitmaps);
        decline_button_ = ButtonState{};
        decline_button_.set_bitmaps(kOfferDeclineBitmaps);
        break;
    case static_cast<int>(UiEvent::BonusBallHover): {  // 0x408d47
        // The argument is the held slot (event payload [edi]). Ball < 0
        // hides 0x30fe; else bitmap 0xd16 + ball at the joker marker + (7, 9).
        const auto slot = argument;
        if (slot < 0 || slot >= rules::kBonusPocketSlots) {
            break;
        }
        const rules::BonusPocket& pocket =
            match.bonus_pockets()[static_cast<std::size_t>(slot)];
        if (pocket.ball < 0) {
            hover_marker_.reset();
            break;
        }
        const int owner = pocket.scorer >= 0 && pocket.scorer <= 1
                              ? pocket.scorer
                              : match.current_player();
        const auto at = static_cast<std::size_t>(owner * 3 + pocket.slot_id);
        hover_marker_ = PlacedBitmap{
            static_cast<std::uint16_t>(kBallIconBase + pocket.ball),
            kBonusX[at] + kHoverMarkerDx, kBonusY[at] + kHoverMarkerDy,
            kHoverMarkerLayer};
        break;
    }
    default:
        break;
    }
}

void GamePanel::begin_bonus_round(std::uint32_t now_ms) {
    clock_start_ = now_ms;
    show_message(kMessageBonusRound, 5, now_ms);  // 0x408cc8
    for (auto& ball : pocket_row_) {              // 0x408cdb: hides 0x30e5..9
        ball.reset();
    }
}

void GamePanel::tick(std::uint32_t now_ms) {
    for (NumberWidget& number : numbers_) {
        number.tick(now_ms);
    }
}

std::vector<ClickTarget> GamePanel::click_targets() const {
    std::vector<ClickTarget> out;
    if (offer_open_) {
        out.push_back({kOfferAcceptId,
                       {accept_button_.bitmap(), kOfferAcceptX, kOfferAcceptY,
                        kOfferAcceptLayer},
                       false});
        out.push_back({kOfferDeclineId,
                       {decline_button_.bitmap(), kOfferDeclineX,
                        kOfferDeclineY, kOfferDeclineLayer},
                       false});
    }
    for (std::size_t i = 0; i < bonus_.size(); ++i) {
        if (bonus_[i] && bonus_button_[i]) {
            out.push_back(
                {static_cast<std::uint16_t>(kJokerFirstId + i), *bonus_[i], true});
        }
    }
    return out;
}

void GamePanel::press(std::uint16_t id, int x, int y, rules::Match& match) {
    if (id == kOfferAcceptId && offer_open_) {
        accept_button_.mouse_down();  // 0x42bbc0
        return;
    }
    if (id == kOfferDeclineId && offer_open_) {
        decline_button_.mouse_down();
        return;
    }
    if (id < kJokerFirstId || id >= kJokerFirstId + 3) {
        return;
    }
    const auto slot = static_cast<std::size_t>(id - kJokerFirstId);
    if (!bonus_[slot] || !bonus_button_[slot]) {
        return;
    }
    // 0x419c60 / 0x41b7f0: the grab offset is kept, the button is dragged
    // and the GameScreen gets event 0xc (0x408e72 -> 0x40c190).
    PlacedBitmap& art = bonus_[slot].value();
    art.bitmap = kJokerDownBitmaps[slot];  // 0x42bbc0: pressed bitmap
    grab_dx_ = x - art.x;
    grab_dy_ = y - art.y;
    drag_id_ = id;
    (void)match.choose_bonus_type(static_cast<int>(slot));
}

bool GamePanel::drag_to(int x, int y) {
    if (drag_id_ == 0) {
        return false;
    }
    // 0x419cc0: the clamp rectangle +0x24..+0x30 is not ported.
    auto& art = bonus_[static_cast<std::size_t>(drag_id_ - kJokerFirstId)];
    if (art) {
        art->x = x - grab_dx_;
        art->y = y - grab_dy_;
    }
    return true;
}

void GamePanel::release(std::uint16_t id, bool over, rules::Match& match,
                        std::uint32_t now_ms) {
    if (id == kOfferAcceptId || id == kOfferDeclineId) {
        ButtonState& button =
            id == kOfferAcceptId ? accept_button_ : decline_button_;
        button.mouse_up(over);  // 0x42bf30
        if (!over || !offer_open_) {
            return;
        }
        // Event 0x15 (0x4090ba): hides 0x30fa..0x30fc first.
        offer_open_ = false;
        if (id == kOfferAcceptId && match.accept_bonus_offer()) {  // 0x409112
            show_message(kMessageChooseBonus, 2, now_ms);          // 0x409bd0
            refresh(match, true, true, true, true, -1, false, now_ms);
        } else if (id == kOfferDeclineId) {
            (void)match.decline_bonus_offer();  // 0x409166 -> event 0x3c
        }
        return;
    }
    if (drag_id_ == 0 || id != drag_id_) {
        return;
    }
    // 0x419da0 / 0x41b8f0: the drag ends with event 0xe (0x408ebe).
    drag_id_ = 0;
    match.drop_bonus_ball();
}

std::vector<PlacedBitmap> GamePanel::bitmaps() const {
    std::vector<PlacedBitmap> out;
    out.push_back({name_, kNameX, kNameY, kNameLayer});
    out.push_back({message_, kMessageX, kMessageY, kMessageLayer});
    if (offer_open_) {
        out.push_back({kOfferDialogBitmap, kOfferDialogX, kOfferDialogY,
                       kOfferDialogLayer});
        for (const ClickTarget& target : click_targets()) {
            if (target.id == kOfferAcceptId || target.id == kOfferDeclineId) {
                out.push_back(target.art);
            }
        }
    }
    if (hover_marker_) {
        out.push_back(*hover_marker_);
    }
    if (group_) {
        out.push_back(*group_);
    }
    for (const auto& marker : bonus_) {
        if (marker) {
            out.push_back(*marker);
        }
    }
    for (const auto& ball : pocket_row_) {
        if (ball) {
            out.push_back(*ball);
        }
    }
    return out;
}

} // namespace poolup::game::panel
