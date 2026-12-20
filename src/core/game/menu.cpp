#include <poolup/game/menu.h>

namespace poolup::game::menu {

namespace {

WidgetRect rect_at(int x, int y, int width, int height) {
    return WidgetRect{x, y, x + width, y + height};
}

} // namespace

// FUN_00413460 @0x413460.
MenuPanel::MenuPanel()
    : Widget(WidgetClass::panel, kPanelId,
             rect_at(kPanelX, kPanelY, kPanelWidth, kPanelHeight),
             kPanelLayer) {
    // 0x4136e6: the background child repeats bitmap 5001 0x6e px below the
    // panel origin. The recovered geometry is kept literally; the lower part
    // stays hidden behind the item slices (see docs/HANDOFF.md).
    auto background = std::make_unique<BitmapWidget>(
        kPanelBackgroundId, kMenuOffUp,
        rect_at(0, kPanelBackgroundY, kPanelWidth, kPanelHeight),
        kPanelBackgroundLayer);
    background_ = static_cast<BitmapWidget*>(&add_child(std::move(background)));

    // 0x41375e..0x41380d: twelve items. 0x4137d5 writes the source row +0x76
    // as the item's y offset (item 0 keeps 0 from the bitmap constructor).
    for (std::size_t i = 0; i < kItemCount; ++i) {
        auto item = std::make_unique<ButtonWidget>(
            static_cast<std::uint16_t>(kFirstItemId + i),
            kItemInitialBitmaps,
            rect_at(0, kItemY[i], kPanelWidth, kItemHeight[i]), kItemLayer);
        const int source_y = kItemY[i];
        item->set_source_y(source_y);
        items_[i] = static_cast<ButtonWidget*>(&add_child(std::move(item)));
    }

    // 0x4137e3..0x41393e: the constructor's own check states. The panel
    // fields are +0x70 = 0 (Pause), +0x6c = 1 (neither one- nor two-player
    // checked), +0x71 = 1 (effects) and +0x72 = 1 (music), so only the last
    // two start checked.
    items_[7]->state().set_checked(true);   // 0x3153 Soundeffects
    items_[7]->state().set_bitmaps(kItemCheckedBitmaps);
    items_[8]->state().set_checked(true);   // 0x3154 Music
    items_[8]->state().set_bitmaps(kItemCheckedBitmaps);

    set_visible(false);
}

// FUN_00413eb0 @0x413eb0.
void MenuPanel::refresh(bool one_player, bool effects, bool music) {
    set_checked(1, false);  // 0x314d Pause
    set_checked(5, one_player);
    set_checked(6, !one_player);
    set_checked(7, effects);
    set_checked(8, music);
}

std::size_t MenuPanel::index_of(std::uint16_t id) noexcept {
    if (id < kFirstItemId || id >= kFirstItemId + kItemCount) {
        return kItemCount;
    }
    return static_cast<std::size_t>(id - kFirstItemId);
}

// FUN_0042ba60 call sites of FUN_00413eb0 and FUN_00413460: the state bitmaps
// change only when the check state changes.
void MenuPanel::set_checked(std::size_t index, bool checked) {
    ButtonState& state = items_[index]->state();
    if (state.checked() == checked) {
        return;
    }
    state.set_checked(checked);
    state.set_bitmaps(checked ? kItemCheckedBitmaps : kItemUncheckedBitmaps);
}

// 0x410cb0: FUN_0041af70(id 0x311c, bitmap 5000, 0, 0x1cd, 0x4e21, 0, 0)
// followed by a write of cursor 0x6b at +0x48.
std::unique_ptr<BitmapWidget> create_menu_tab() {
    auto tab = std::make_unique<BitmapWidget>(
        kMenuTabId, kMenuTabBitmap, rect_at(0, 0x1cd, kPanelWidth, 0x13),
        0x4e21);
    tab->set_cursor_id(0x6b);
    return tab;
}

// FUN_0042fa80 @0x42fa80 with the arguments of the screen constructors.
std::unique_ptr<Widget> create_catcher() {
    auto catcher = std::make_unique<CatcherWidget>(
        kCatcherId, rect_at(0, 0, 0x280, 0x1e0), 0x4e1f);
    catcher->set_visible(false);
    return catcher;
}

} // namespace poolup::game::menu
