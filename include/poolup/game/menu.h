#ifndef POOLUP_GAME_MENU_H
#define POOLUP_GAME_MENU_H

// ============================================================================
// Menu panel and screen furniture.
//
// FUN_00413460 @0x413460 — panel 0x311d: class 0x464d, (x, y) = (param_2,
//                          param_3), layer param_4, 0xaf x 0x1c1. The screen
//                          creates it with FUN_00413460(id, 0, 0x6e, 20000,
//                          parent). The panel skips its own bitmap (+0x6c =
//                          1) and adds:
//                          - a child 0x3131 (param_1 + 0x14) with bitmap
//                            5001 at relative (0, 0x6e), layer 20001, size
//                            0xaf x 0x1c1 (FUN_0041b070 call at 0x4136e6);
//                          - twelve buttons 0x314c..0x3157 at relative
//                            (0, y) with y and height from the tables
//                            DAT_004530f0 / DAT_004530f4, layer 20002,
//                            width 0xaf (FUN_0042b7e0 call at 0x4137a0).
//                          Each item's source row +0x76 is its y offset, so
//                          the items paint horizontal slices of the menu art.
//                          The bitmap sets are 5001/5001/5002 initially and
//                          5003/5002/5004 when checked; a check-state change
//                          via FUN_00413eb0 rewrites them to 5001/5004/5002
//                          (unchecked) or 5003/5002/5004 (checked).
// FUN_00413eb0 @0x413eb0 — refresh: item 0x314d (Pause) returns to unchecked,
//                          0x3151/0x3152 follow the one-player flag (+0xe4),
//                          0x3153 follows the effects setting, 0x3154 the
//                          music setting.
// 0x410c20 — every non-game screen creates the same furniture: bitmap 5100
//            (menu8grn) at (0, 0), the Menu tab 0x311c (bitmap 5000 at
//            (0, 0x1cd), layer 0x4e21, cursor 0x6b), the catcher 0x3118
//            (0x42fa80, 640 x 480, layer 0x4e1f, hidden) and the panel 0x311d
//            at (0, 0x6e), layer 0x4e20, hidden.
// ============================================================================

#include <poolup/game/widget.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace poolup::game::menu {

// Bitmap ids of the menu art (MSF ids).
inline constexpr std::uint16_t kMenuTabBitmap = 5000;       // "menu", 175x19
inline constexpr std::uint16_t kMenuOffUp = 5001;           // "menuoffu"
inline constexpr std::uint16_t kMenuOffHi = 5002;           // "menuoffh"
inline constexpr std::uint16_t kMenuOnUp = 5003;            // "menuonup"
inline constexpr std::uint16_t kMenuOnHi = 5004;            // "menuonhi"
inline constexpr std::uint16_t kScreenBackgroundBitmap = 5100;  // menu8grn
inline constexpr std::uint16_t kStandingsBitmap = 6800;         // wedstrijd
inline constexpr std::uint16_t kTableBitmap = 1000;             // poolgame

// Widget ids.
inline constexpr std::uint16_t kPanelId = 0x311d;
inline constexpr std::uint16_t kPanelBackgroundId = 0x3131;
inline constexpr std::uint16_t kMenuTabId = 0x311c;
inline constexpr std::uint16_t kCatcherId = 0x3118;
inline constexpr std::uint16_t kFirstItemId = 0x314c;
inline constexpr std::uint16_t kItemCount = 12;
inline constexpr std::uint16_t kNewGameItemId = 0x314c;
inline constexpr std::uint16_t kPauseItemId = 0x314d;
inline constexpr std::uint16_t kHallOfFameItemId = 0x314e;
inline constexpr std::uint16_t kWedstrijdItemId = 0x314f;
inline constexpr std::uint16_t kControlsItemId = 0x3150;
inline constexpr std::uint16_t kOnePlayerItemId = 0x3151;
inline constexpr std::uint16_t kTwoPlayersItemId = 0x3152;
inline constexpr std::uint16_t kEffectsItemId = 0x3153;
inline constexpr std::uint16_t kMusicItemId = 0x3154;
inline constexpr std::uint16_t kAboutItemId = 0x3155;
inline constexpr std::uint16_t kQuitItemId = 0x3156;
inline constexpr std::uint16_t kSpacerItemId = 0x3157;

// Geometry of FUN_00413460, created by the screens at (0, 0x6e).
inline constexpr int kPanelX = 0;
inline constexpr int kPanelY = 0x6e;
inline constexpr int kPanelLayer = 20000;
inline constexpr int kPanelWidth = 0xaf;
inline constexpr int kPanelHeight = 0x1c1;
inline constexpr int kPanelBackgroundLayer = kPanelLayer + 1;
inline constexpr int kPanelBackgroundY = 0x6e;
inline constexpr int kItemLayer = kPanelLayer + 2;
// DAT_004530f0 and DAT_004530f4; item 0 height is forced to 0x1a because
// DAT_004530f0[0] is 4098 (0x413771).
inline constexpr std::array<int, kItemCount> kItemY{
    0, 26, 66, 89, 110, 152, 170, 213, 233, 275, 300, 345};
inline constexpr std::array<int, kItemCount> kItemHeight{
    0x1a, 0x28, 0x17, 0x15, 0x2a, 0x12, 0x2b, 0x14, 0x2a, 0x19, 0x2d, 0x37};

// State bitmap sets of FUN_00413460 (aa18/aa14/aa0c/aa10 = 5001..5004).
inline constexpr ButtonBitmaps kItemInitialBitmaps{kMenuOffUp, kMenuOffUp,
                                                   kMenuOffHi, 0};
inline constexpr ButtonBitmaps kItemCheckedBitmaps{kMenuOnUp, kMenuOffHi,
                                                   kMenuOnHi, 0};
inline constexpr ButtonBitmaps kItemUncheckedBitmaps{kMenuOffUp, kMenuOnHi,
                                                     kMenuOffHi, 0};

// Panel of FUN_00413460. The screen calls refresh() after creating it, as
// FUN_00413460 itself ends with FUN_00413eb0.
class MenuPanel : public Widget {
public:
    MenuPanel();

    // FUN_00413eb0: the Pause item returns to unchecked; the other checked
    // items follow the recovered application flags.
    void refresh(bool one_player, bool effects, bool music);

    [[nodiscard]] ButtonWidget& item(std::size_t index) {
        return *items_[index];
    }
    [[nodiscard]] const ButtonWidget& item(std::size_t index) const {
        return *items_[index];
    }
    [[nodiscard]] BitmapWidget& background() { return *background_; }
    [[nodiscard]] const BitmapWidget& background() const { return *background_; }

    // Index 0..11 for the panel item id, or kItemCount when the id is not an
    // item.
    [[nodiscard]] static std::size_t index_of(std::uint16_t id) noexcept;

private:
    void set_checked(std::size_t index, bool checked);

    std::array<ButtonWidget*, kItemCount> items_{};
    BitmapWidget* background_ = nullptr;
};

// Bitmap 5000 at (0, 0x1cd), layer 0x4e21, cursor 0x6b (0x410cb0).
std::unique_ptr<BitmapWidget> create_menu_tab();

// Catcher 0x3118 (0x42fa80): 640 x 480 at (0, 0), layer 0x4e1f, hidden.
std::unique_ptr<Widget> create_catcher();

} // namespace poolup::game::menu

#endif // POOLUP_GAME_MENU_H
