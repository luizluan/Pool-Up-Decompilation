#ifndef POOLUP_GAME_GAME_PANEL_H
#define POOLUP_GAME_GAME_PANEL_H

// ============================================================================
// Game screen panel — port of the score and message widgets of the game
// screen (constructor 0x407d0a..0x407e3b, event handler 0x408530).
//
// FUN_00416b80 @0x416b80 — number widget constructor
// FUN_004171e0 @0x4171e0 — number widget: set value
// FUN_00417230 @0x417230 — number widget: counting step
// FUN_00417360 @0x417360 — number widget: timer tick
// FUN_00416db0 @0x416db0 — number widget: render (digit bounce)
// FUN_00417070 @0x417070 — number widget: paint
// FUN_004094b0 @0x4094b0 — panel refresh (name, numbers, group, bonus)
// FUN_004099d0 @0x4099d0 — pocketed ball (message and ball row)
// FUN_00409bd0 @0x409bd0 — message bitmap with priority
//
// The model is platform independent: it records which MSF bitmap each
// widget shows and where. Drawing is left to the host.
//
// FUN_0040879a (event 0x4d) — bonus offer dialog 0x30fa..0x30fc
// FUN_00409090 (event 0x15) — offer buttons; joker drag events 0xc / 0xe
// FUN_00408d47 (event 0x46) — hover marker 0x30fe
//
// Not ported (recorded in docs/HANDOFF.md): sounds of 0x4093c0, the table
// widget calls 0x410630 / 0x4105d0 / 0x410210, the frame animation of the
// joker buttons (0x42b570, player state 3 or 4), the clamp rectangle of the
// drag (0x419cc0, +0x24..+0x30), the time-based score of mode 2 (0x4050f0
// branch), and the Hall of Fame object of event 0x41.
// ============================================================================

#include <poolup/game/rules.h>
#include <poolup/game/widget.h>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace poolup::game::panel {

// MSF bitmap identifiers used by the panel.
inline constexpr std::uint16_t kDigitsBitmap = 5005;       // 0x138d "cijfers"
inline constexpr int kDigitFrames = 10;                    // 0x41e220(bmp, 10)
inline constexpr std::uint16_t kFirstMessage = 0x1396;     // 0x407d48
inline constexpr std::uint16_t kMessageBallPocketed = 0x1392;
inline constexpr std::uint16_t kMessageEightBall = 0x1393;
inline constexpr std::uint16_t kMessageCueBall = 0x1394;
inline constexpr std::uint16_t kMessageBonus = 0x139a;
inline constexpr std::uint16_t kMessageWrongPocket = 0x13a0;
inline constexpr std::uint16_t kMessageCalledPocket = 0x13a1;
inline constexpr std::uint16_t kMessageFoul = 0x13a2;
inline constexpr std::uint16_t kBallIconBase = 0xd16;      // 3350 + ball
inline constexpr std::uint16_t kGroupSolids = 0xd1b;
inline constexpr std::uint16_t kGroupStripes = 0xd25;

// Message rectangle (widget 0x30e4, 0x407d37): position and layer.
inline constexpr int kMessageX = 0x1ea;
inline constexpr int kMessageY = 0x169;
inline constexpr int kMessageLayer = 0xb;
// Player name (widget 0x30e3, 0x407cf1).
inline constexpr int kNameX = 0xe0;
inline constexpr int kNameY = 0x173;
inline constexpr int kNameLayer = 5;
// Row of pocketed balls (widgets 0x30e5..0x30e9, 0x409b5a).
inline constexpr int kPocketRowX = 0x255;
inline constexpr int kPocketRowY = 0x1bb;
inline constexpr int kPocketRowLayer = 0xc;
inline constexpr int kPocketRowStep = -25;  // vtable+100(0xffffffe7, 0)
inline constexpr int kPocketRowLength = 5;  // ids 0x30e5..0x30e9
inline constexpr int kGroupLayer = 6;
// A message of any priority replaces the current one after this time.
inline constexpr std::uint32_t kMessageHoldMs = 4000;
// Hall of Fame screen 0x2006 (0x417580): score number widgets 0x313e+i are
// 4 digits at x 0x15e, y = table 0x453c28[i]; the name bitmap 0x3147+rank is
// at x 0xb4 (its y is not yet confirmed).
inline constexpr int kHofDigits = 4;
inline constexpr int kHofScoreX = 0x15e;
inline constexpr int kHofNameX = 0xb4;
inline constexpr std::array<int, 8> kHofEntryY{88,  114, 140, 166,
                                              192, 218, 244, 270};

// FUN_00417230: counting step. Every decimal place present in |difference|
// contributes one unit of that place, so each place moves one digit per
// tick (1234 → 1111). The sign follows the difference.
[[nodiscard]] int counter_step(int difference) noexcept;

// Digit bounce offsets of 0x416db0 (table at 0x453a90).
inline constexpr std::array<int, 6> kBounceOffsets{0, 7, -4, 2, -1, 0};

// Number widget (class at vtable 0x453b08, constructor 0x416b80) with the
// real-time timer (+0xbd set) used by the game panel.
class NumberWidget {
public:
    NumberWidget() = default;
    // x, y, layer, digit count (+0x9c, capped at 10), tick interval in ms
    // (+0xac) and the clock at construction (+0xb0).
    NumberWidget(int x, int y, int layer, int digits, std::uint32_t interval_ms,
                 std::uint32_t now_ms);

    // 0x4171e0: negative values become 0. Returns false when the target is
    // unchanged. `immediate` shows the value at once; otherwise the timer
    // counts towards it (the panel widgets have +0xbc set).
    bool set_value(int value, bool immediate);
    // 0x417360, real-time branch: every `interval` ms move the shown value
    // one counting step towards the target, then render (0x416db0).
    void tick(std::uint32_t now_ms);
    // vtable+0x68: move the widget.
    void move_to(int x, int y) noexcept {
        x_ = x;
        y_ = y;
    }

    struct Digit {
        int value = 0;     // frame of 5005 (0..9)
        int x = 0;         // left of the 14-pixel cell is x + cell · index
        int y_offset = 0;  // bounce, clipped to the widget rectangle
    };
    // Paint (0x417070): digit i counted from the left.
    [[nodiscard]] Digit digit(int index) const noexcept;

    [[nodiscard]] int x() const noexcept { return x_; }
    [[nodiscard]] int y() const noexcept { return y_; }
    [[nodiscard]] int layer() const noexcept { return layer_; }
    [[nodiscard]] int digits() const noexcept { return digits_; }
    [[nodiscard]] int target() const noexcept { return target_; }
    [[nodiscard]] int shown() const noexcept { return shown_; }

private:
    void render();  // 0x416db0

    int x_ = 0;
    int y_ = 0;
    int layer_ = 0;
    int digits_ = 1;
    int target_ = 0;     // +0xa0
    int shown_ = 0;      // +0xa4
    int drawn_ = 0;      // +0xa8
    std::uint32_t interval_ = 0x32;  // +0xac
    std::uint32_t last_ = 0;         // +0xb0
    std::array<int, 10> bounce_{};   // +0xc0, one per digit
};

// Offer dialog (event 0x4d, 0x40879a): bitmap widget 0x30fa and the buttons
// 0x30fb (accept) and 0x30fc (decline).
inline constexpr std::uint16_t kOfferDialogId = 0x30fa;
inline constexpr std::uint16_t kOfferAcceptId = 0x30fb;
inline constexpr std::uint16_t kOfferDeclineId = 0x30fc;
inline constexpr std::uint16_t kOfferDialogBitmap = 0xe10;
inline constexpr int kOfferDialogX = 0xe5;
inline constexpr int kOfferDialogY = 0x122;
inline constexpr int kOfferDialogLayer = 0x15;
inline constexpr ButtonBitmaps kOfferAcceptBitmaps{0xe1a, 0xe1c, 0xe1b, 0};
inline constexpr int kOfferAcceptX = 0x147;
inline constexpr int kOfferAcceptY = 0x171;
inline constexpr int kOfferAcceptLayer = 0x16;
inline constexpr ButtonBitmaps kOfferDeclineBitmaps{0xe24, 0xe26, 0xe25, 0};
inline constexpr int kOfferDeclineX = 0x105;
inline constexpr int kOfferDeclineY = 0x171;
inline constexpr int kOfferDeclineLayer = 0x17;
inline constexpr std::uint16_t kMessageChooseBonus = 0x139b;
inline constexpr std::uint16_t kMessageBonusRound = 0x1397;  // 0x408cc8
// Diamond points lose 11.111 per second (0x4050f0: x 0x451934 x 0x451a34).
inline constexpr float kDiamondPointsPerMs = 11.11111f * 0.001f;
// Joker buttons 0x30f6..0x30f8 (0x4094b0, table 0x451bb0 up / 0x451bb8 down).
inline constexpr std::uint16_t kJokerFirstId = 0x30f6;
inline constexpr std::array<std::uint16_t, 3> kJokerUpBitmaps{3500, 3510, 3520};
inline constexpr std::array<std::uint16_t, 3> kJokerDownBitmaps{3501, 3511, 3521};
// Hover marker 0x30fe (0x408d47): ball icon 0xd16 + ball at slot + (7, 9).
inline constexpr std::uint16_t kHoverMarkerId = 0x30fe;
inline constexpr int kHoverMarkerDx = 7;
inline constexpr int kHoverMarkerDy = 9;
inline constexpr int kHoverMarkerLayer = 0xe;

// A bitmap child of the game screen.
struct PlacedBitmap {
    std::uint16_t bitmap = 0;
    int x = 0;
    int y = 0;
    int layer = 0;
};

// A button child that takes the mouse: the offer buttons and the joker
// buttons while the player is choosing (player state 3 or 4).
struct ClickTarget {
    std::uint16_t id = 0;
    PlacedBitmap art{};
    bool draggable = false;
};

class GamePanel {
public:
    explicit GamePanel(std::uint32_t now_ms = 0);

    // 0x4094b0 with the mode-0/1 branches. `player` < 0 selects the current
    // player. `immediate` is the last argument (passed to the points widget).
    void refresh(rules::Match& match, bool name, bool numbers, bool group,
                 bool bonus, int player, bool immediate, std::uint32_t now_ms);
    // 0x4050f0 for `player` (< 0: the current one) at `now_ms`. Mode 2
    // subtracts the running diamond clock from the points without
    // recomputing accuracy; other modes recompute it.
    [[nodiscard]] int points_for(rules::Match& match, int player,
                                 std::uint32_t now_ms) const;
    // 0x409bd0.
    void show_message(std::uint16_t bitmap, int priority, std::uint32_t now_ms);
    // 0x4099d0 (mode 0/1). `ball_exists` is the simulator slot test at the
    // end of 0x4099d0.
    void show_pocketed(rules::Match& match, int ball, bool foul,
                       bool ball_exists, std::uint32_t now_ms);
    // Event handler 0x408530 for the events the rules emit, plus the shot
    // event 0x2f. `ball_exists` answers the 0x4099d0 slot test.
    void on_event(rules::Match& match, int event, int argument,
                  bool ball_exists, std::uint32_t now_ms);
    void tick(std::uint32_t now_ms);

    // Event 0x4f, after the new diamond table exists (0x408cc8..0x408cf8):
    // message 0x1397 with priority 5 and the pocketed-ball row is cleared.
    // The table's clock starts at its construction (0x403e26 -> +0x98).
    void begin_bonus_round(std::uint32_t now_ms);

    // --- Mouse on the offer buttons and the joker buttons ------------------
    // Buttons that currently take the mouse, any order (the host sorts them
    // by layer, highest first, and hit-tests with the bitmap size).
    [[nodiscard]] std::vector<ClickTarget> click_targets() const;
    // Button mouse down (0x42bbc0). A joker button also starts the drag
    // (0x419c60): `x`/`y` is the cursor, the grab offset is kept, and the
    // GameScreen receives event 0xc (0x408e72 -> choose_bonus_type).
    void press(std::uint16_t id, int x, int y, rules::Match& match);
    // Mouse move while a joker is dragged (0x419cc0): the button follows the
    // cursor. Returns true while a drag is active.
    bool drag_to(int x, int y);
    // Button mouse up (0x42bf30). `over` is the cursor being over the
    // button. Ends a drag with event 0xe (0x408ebe -> drop_bonus_ball); an
    // offer button that is released over itself raises event 0x15.
    void release(std::uint16_t id, bool over, rules::Match& match,
                 std::uint32_t now_ms);
    [[nodiscard]] bool dragging() const noexcept { return drag_id_ != 0; }
    [[nodiscard]] bool offer_open() const noexcept { return offer_open_; }
    [[nodiscard]] const std::optional<PlacedBitmap>& hover_marker() const noexcept {
        return hover_marker_;
    }

    [[nodiscard]] const std::array<NumberWidget, 3>& numbers() const noexcept {
        return numbers_;
    }
    // Every bitmap child, unordered (sort by layer to draw).
    [[nodiscard]] std::vector<PlacedBitmap> bitmaps() const;
    [[nodiscard]] std::uint16_t message() const noexcept { return message_; }
    [[nodiscard]] std::uint16_t name() const noexcept { return name_; }
    [[nodiscard]] const std::optional<PlacedBitmap>& group_icon() const noexcept {
        return group_;
    }
    [[nodiscard]] const std::array<std::optional<PlacedBitmap>, kPocketRowLength>&
    pocket_row() const noexcept {
        return pocket_row_;
    }

private:
    std::uint16_t name_ = 0x13ba;  // first entry of 0x451b54
    std::uint16_t message_ = kFirstMessage;
    int message_priority_ = -1;      // +0x110
    std::uint32_t message_time_ = 0;  // +0x90
    std::array<NumberWidget, 3> numbers_{};  // 0x30f3, 0x30f4, 0x30f5
    std::optional<PlacedBitmap> group_{};    // 0x30f1
    std::array<std::optional<PlacedBitmap>, 3> bonus_{};  // 0x30f6..0x30f8
    std::array<bool, 3> bonus_button_{};  // button (state 3/4) instead of bitmap
    // Offer dialog 0x30fa..0x30fc.
    bool offer_open_ = false;
    ButtonState accept_button_{};
    ButtonState decline_button_{};
    // Drag of a joker button.
    std::uint16_t drag_id_ = 0;
    std::optional<std::uint32_t> clock_start_{};  // table +0x98 (mode 2)
    int grab_dx_ = 0;
    int grab_dy_ = 0;
    std::optional<PlacedBitmap> hover_marker_{};  // 0x30fe
    // 0x30e5 (newest, index 0) .. 0x30e9 (oldest).
    std::array<std::optional<PlacedBitmap>, kPocketRowLength> pocket_row_{};
};

} // namespace poolup::game::panel

#endif // POOLUP_GAME_GAME_PANEL_H
