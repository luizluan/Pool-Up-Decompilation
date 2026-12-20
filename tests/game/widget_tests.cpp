// Widget framework (0x419530, 0x41a260, 0x41a200, 0x41a440, 0x419fb0,
// 0x41a480, 0x419600), button state machine (0x42b7e0, 0x42b9c0, 0x42bad0,
// 0x42bbc0, 0x42bf30) and the menu panel (0x413460, 0x413eb0, 0x410c20).
//
// Expected values follow the recovered instructions cited in each check.

#include <poolup/game/menu.h>
#include <poolup/game/widget.h>

#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << "\n";
    if (!condition) {
        ++failures;
    }
}

using namespace poolup::game;
using namespace poolup::game::menu;

std::vector<std::uint16_t> paint_ids(const Widget& root) {
    std::vector<std::uint16_t> ids;
    root.visit_paint_order([&ids](const Widget& node) { ids.push_back(node.id()); });
    return ids;
}

} // namespace

int main() {
    // --- Insert order (0x41a260, 0x41a200) --------------------------------
    {
        Widget root(WidgetClass::panel, 0x100, {0, 0, 640, 480}, 0);
        root.add_child(std::make_unique<BitmapWidget>(0x101, 10, WidgetRect{0, 0, 1, 1}, 5));
        root.add_child(std::make_unique<BitmapWidget>(0x102, 10, WidgetRect{0, 0, 1, 1}, 3));
        root.add_child(std::make_unique<BitmapWidget>(0x103, 10, WidgetRect{0, 0, 1, 1}, 5));
        root.add_child(std::make_unique<BitmapWidget>(0x104, 10, WidgetRect{0, 0, 1, 1}, 4));
        check(paint_ids(root) == std::vector<std::uint16_t>{0x100, 0x102, 0x104, 0x103, 0x101},
              "children ascend by layer; equal layers are newest first (0x41a200)");
        check(root.children()[0]->id() == 0x102 && root.children()[1]->id() == 0x104 &&
                  root.children()[2]->id() == 0x103 && root.children()[3]->id() == 0x101,
              "first child list order matches the paint order");
    }

    // --- Remove and reparent (0x41a260 unlinks) ---------------------------
    {
        Widget root(WidgetClass::panel, 0x200, {0, 0, 640, 480}, 0);
        auto child = std::make_unique<BitmapWidget>(0x201, 10, WidgetRect{0, 0, 1, 1}, 1);
        Widget& first = root.add_child(std::move(child));
        check(first.parent() == &root && root.children().size() == 1,
              "add_child links the parent");
        Widget other(WidgetClass::panel, 0x202, {0, 0, 10, 10}, 0);
        other.add_child(root.remove_child(&first));
        check(first.parent() == &other && root.children().empty() &&
                  other.children().size() == 1,
              "remove_child unlinks and add_child takes the new parent");
        check(root.remove_child(&first) == nullptr, "removing a non-child returns null");
    }

    // --- Find by id (0x41a440) --------------------------------------------
    {
        Widget root(WidgetClass::panel, 0x300, {0, 0, 640, 480}, 0);
        auto parent = std::make_unique<BitmapWidget>(0x301, 10, WidgetRect{0, 0, 100, 100}, 1);
        auto grandchild = std::make_unique<BitmapWidget>(0x302, 11, WidgetRect{0, 0, 10, 10}, 1);
        parent->add_child(std::move(grandchild));
        root.add_child(std::move(parent));
        root.add_child(std::make_unique<BitmapWidget>(0x303, 12, WidgetRect{0, 0, 10, 10}, 0));
        check(root.find(0x302) != nullptr && root.find(0x302)->id() == 0x302,
              "find descends into grandchildren");
        check(root.find(0x300) == &root, "find checks the node itself first");
        check(root.find(0x399) == nullptr, "unknown id returns null");
    }

    // --- Absolute rect (0x419fb0) -----------------------------------------
    {
        Widget root(WidgetClass::panel, 0x400, {10, 20, 300, 400}, 0);
        auto child = std::make_unique<BitmapWidget>(0x401, 10, WidgetRect{1, 2, 6, 8}, 1);
        child->add_child(std::make_unique<BitmapWidget>(0x402, 11, WidgetRect{3, 4, 10, 12}, 1));
        root.add_child(std::move(child));
        const WidgetRect child_rect = root.find(0x401)->absolute_rect();
        const WidgetRect leaf_rect = root.find(0x402)->absolute_rect();
        check(child_rect.left == 11 && child_rect.top == 22 && child_rect.right == 16 &&
                  child_rect.bottom == 28,
              "child rect adds the parent offset (0x419fb0)");
        check(leaf_rect.left == 14 && leaf_rect.top == 26 && leaf_rect.right == 21 &&
                  leaf_rect.bottom == 34,
              "leaf rect sums every ancestor");
    }

    // --- Hit test (0x41a480) ----------------------------------------------
    {
        Widget root(WidgetClass::panel, 0x500, {0, 0, 640, 480}, 0);
        root.add_child(std::make_unique<BitmapWidget>(0x501, 10, WidgetRect{0, 0, 20, 20}, 5));
        root.add_child(std::make_unique<BitmapWidget>(0x502, 11, WidgetRect{0, 0, 20, 20}, 5));
        check(root.hit_test(5, 5)->id() == 0x501,
              "equal layers: the older sibling is on top and wins the hit test");
        check(root.hit_test(50, 50)->id() == 0x500,
              "the root hits when no child contains the point");

        auto hidden = std::make_unique<BitmapWidget>(0x503, 12, WidgetRect{0, 0, 20, 20}, 9);
        hidden->add_child(std::make_unique<BitmapWidget>(0x504, 13, WidgetRect{0, 0, 20, 20}, 1));
        hidden->set_visible(false);
        root.add_child(std::move(hidden));
        check(root.hit_test(5, 5)->id() == 0x501,
              "a hidden subtree is skipped even above visible siblings");
        root.set_visible(false);
        check(root.hit_test(5, 5) == nullptr, "a hidden root rejects every point");
    }

    // --- Button state machine (0x42bad0, 0x42bbc0, 0x42bf30) -------------
    {
        ButtonState state;
        state.set_bitmaps(ButtonBitmaps{5001, 5001, 5002, 0});
        check(state.bitmap() == 5001, "a button starts on the up bitmap");
        state.hover_enter();
        check(state.hovered() && state.slot() == ButtonState::Slot::up && state.bitmap() == 5001,
              "hover enter does nothing when +0x90 is 0 (0x42bad0)");
        state.mouse_down();
        check(state.pressed() && state.bitmap() == 5001,
              "mouse down selects +0x88 (5001 for a raw panel item)");
        state.mouse_up(true);
        check(!state.pressed() && state.bitmap() == 5002,
              "release over the button selects +0x8c when +0x90 is 0 (0x42bf30)");
        state.hover_leave();
        check(!state.hovered() && state.bitmap() == 5001,
              "hover leave returns to +0x84");

        ButtonState hovered;
        hovered.set_bitmaps(ButtonBitmaps{100, 110, 120, 130});
        hovered.hover_enter();
        check(hovered.bitmap() == 130, "hover enter selects +0x90 when present");
        hovered.mouse_down();
        check(hovered.bitmap() == 110, "mouse down wins over hover");
        hovered.mouse_up(false);
        check(hovered.bitmap() == 100, "release outside returns to +0x84");
        hovered.hover_enter();
        hovered.mouse_up(true);
        check(hovered.bitmap() == 130, "release over prefers +0x90 over +0x8c");

        check(ButtonState{}.uses_frames(),
              "an empty set is frame mode because every id equals up (0x42b9c0)");
        ButtonState frames;
        frames.set_bitmaps(ButtonBitmaps{5001, 5001, 5001, 0});
        check(frames.uses_frames(), "equal states share one bitmap and use frames (+0x83)");
        ButtonState zero;
        zero.set_bitmaps(ButtonBitmaps{5001, 0, 0, 0});
        check(zero.uses_frames(), "zero states count as shared frames");
    }

    // --- Menu panel geometry (0x413460) -----------------------------------
    {
        MenuPanel panel;
        check(panel.id() == kPanelId && panel.widget_class() == WidgetClass::panel,
              "panel 0x311d with class 0x464d");
        check(panel.rect().left == 0 && panel.rect().top == 0x6e &&
                  panel.rect().right == 0xaf && panel.rect().bottom == 0x6e + 0x1c1,
              "panel at (0, 0x6e), 0xaf x 0x1c1 (0x413460 call site)");
        check(panel.layer() == 20000 && !panel.visible(),
              "panel layer 20000, hidden by the screen constructor");
        check(panel.paint_bitmap() == 0, "the panel skips its own bitmap (+0x6c = 1)");

        check(panel.background().id() == kPanelBackgroundId &&
                  panel.background().bitmap_id() == kMenuOffUp,
              "background child 0x3131 with bitmap 5001");
        const WidgetRect background = panel.background().absolute_rect();
        check(background.left == 0 && background.top == 220 && background.right == 0xaf &&
                  background.bottom == 220 + 0x1c1,
              "background child sits 0x6e below the panel (open point: rows 220..455 are hidden)");
        check(panel.background().layer() == 20001,
              "background child layer 20001, below the items");

        check(panel.item(0).id() == kNewGameItemId && panel.item(11).id() == kSpacerItemId,
              "items 0x314c..0x3157");
        check(panel.item(0).rect().top == 0 && panel.item(0).rect().bottom == 0x1a,
              "item 0 at y 0 with the forced height 0x1a");
        check(panel.item(4).rect().top == 110 && panel.item(4).rect().bottom == 152 &&
                  panel.item(4).paint_source_y() == 110,
              "item 4 at y 110, height 0x2a, source row 110");
        check(panel.item(11).rect().top == 345 && panel.item(11).rect().bottom == 400 &&
                  panel.item(11).paint_source_y() == 345,
              "item 11 at y 345, height 55, source row 345");
        for (std::size_t i = 0; i < kItemCount; ++i) {
            check(panel.item(i).absolute_rect().top == 0x6e + kItemY[i] &&
                      panel.item(i).absolute_rect().height() == kItemHeight[i] &&
                      panel.item(i).rect().right == kPanelWidth,
                  "item " + std::to_string(i) + " at 0x6e + its table offset");
        }

        panel.set_visible(true);
        const auto ids = paint_ids(panel);
        check(ids.front() == kPanelId && ids[1] == kPanelBackgroundId &&
                  ids[2] == kSpacerItemId && ids.back() == kNewGameItemId,
              "paint order: panel, background, newest item first, item 0 last");

        check(panel.hit_test(10, 115)->id() == kNewGameItemId,
              "hit test returns item 0 at its top band");
        check(panel.hit_test(10, 225)->id() == kFirstItemId + 4,
              "items stay above the background child");
        check(panel.find(kPauseItemId) == &panel.item(1), "find locates an item by id");
    }

    // --- Panel refresh (0x413eb0) -----------------------------------------
    {
        MenuPanel panel;
        check(panel.item(7).state().checked() &&
                  panel.item(7).state().bitmaps().up == kMenuOnUp &&
                  panel.item(7).state().bitmaps().pressed == kMenuOffHi &&
                  panel.item(7).state().bitmaps().highlight == kMenuOnHi,
              "effects item starts checked with 5003/5002/5004 (0x41393e)");
        check(panel.item(8).state().checked(), "music item starts checked");
        check(!panel.item(5).state().checked() && !panel.item(6).state().checked(),
              "player items start unchecked (panel +0x6c = 1)");

        panel.refresh(false, true, true);
        check(!panel.item(5).state().checked() && panel.item(6).state().checked(),
              "two-player mode checks 0x3152");
        check(panel.item(6).state().bitmaps().up == kMenuOnUp &&
                  panel.item(6).state().bitmaps().pressed == kMenuOffHi,
              "a newly checked item gets 5003/5002/5004");
        check(panel.item(5).state().bitmaps().pressed == kMenuOffUp,
              "an item that was never rewritten keeps the constructor's pressed 5001");

        panel.refresh(true, false, false);
        check(panel.item(5).state().checked() && !panel.item(6).state().checked(),
              "one-player mode checks 0x3151 and unchecks 0x3152");
        check(panel.item(6).state().bitmaps().up == kMenuOffUp &&
                  panel.item(6).state().bitmaps().pressed == kMenuOnHi &&
                  panel.item(6).state().bitmaps().highlight == kMenuOffHi,
              "unchecked after a change: 5001/5004/5002 (0x413eb0)");
        check(!panel.item(7).state().checked() && !panel.item(8).state().checked(),
              "effect and music settings clear their items");

        panel.item(1).state().set_checked(true);
        panel.item(1).state().set_bitmaps(kItemCheckedBitmaps);
        panel.refresh(true, false, false);
        check(!panel.item(1).state().checked(),
              "refresh always resets the Pause item 0x314d");
        check(panel.item(1).state().bitmaps().up == kMenuOffUp &&
                  panel.item(1).state().bitmaps().pressed == kMenuOnHi,
              "the reset Pause item gets the refreshed unchecked set");
    }

    // --- Screen furniture (0x410c20) --------------------------------------
    {
        auto tab = create_menu_tab();
        check(tab->id() == kMenuTabId && tab->bitmap_id() == kMenuTabBitmap,
              "Menu tab 0x311c with bitmap 5000");
        check(tab->rect().left == 0 && tab->rect().top == 0x1cd &&
                  tab->rect().right == 0xaf && tab->rect().bottom == 0x1e0,
              "Menu tab at (0, 0x1cd), 175 x 19");
        check(tab->layer() == 0x4e21 && tab->cursor_id() == 0x6b,
              "Menu tab layer 0x4e21 with cursor 0x6b");

        auto catcher = create_catcher();
        check(catcher->id() == kCatcherId && catcher->widget_class() == WidgetClass::catcher,
              "catcher 0x3118 with class 0x4873");
        check(catcher->rect().left == 0 && catcher->rect().top == 0 &&
                  catcher->rect().right == 0x280 && catcher->rect().bottom == 0x1e0,
              "catcher covers 640 x 480");
        check(catcher->layer() == 0x4e1f && !catcher->visible(),
              "catcher layer 0x4e1f, hidden by the screen constructor");
    }

    // --- Event chain (0x4192c0, 0x419330, 0x419390) ------------------------
    // The widget mouse slots send their events up the tree: bitmap 0x11/0x12,
    // button 0x15 on release over it, catcher 0x19/0x1a.
    {
        Widget root(WidgetClass::panel, 0x400, {0, 0, 640, 480}, 0);
        std::vector<std::pair<std::uint32_t, std::uint32_t>> seen;
        root.set_event_handler([&seen](std::uint32_t event, std::uint32_t arg1,
                                       std::uint32_t) {
            seen.emplace_back(event, arg1);
            return true;
        });
        auto panel = std::make_unique<Widget>(WidgetClass::panel, 0x401,
                                              WidgetRect{0, 0, 100, 100}, 1);
        auto* button = static_cast<ButtonWidget*>(
            &panel->add_child(std::make_unique<ButtonWidget>(
                0x402, ButtonBitmaps{10, 11, 12, 0},
                WidgetRect{0, 0, 10, 10}, 2)));
        Widget& panel_ref = root.add_child(std::move(panel));
        auto* tab = static_cast<BitmapWidget*>(
            &root.add_child(std::make_unique<BitmapWidget>(
                0x403, 10, WidgetRect{0, 0, 10, 10}, 3)));
        auto* catcher = static_cast<CatcherWidget*>(&root.add_child(
            std::make_unique<CatcherWidget>(0x404, WidgetRect{0, 0, 640, 480},
                                            4)));

        seen.clear();
        check(tab->mouse_down(5, 5) && seen.size() == 1 &&
                  seen[0] == std::pair<std::uint32_t, std::uint32_t>{0x11, 0x403},
              "bitmap mouse down sends 0x11 with its id (0x41b460)");
        seen.clear();
        check(tab->mouse_up(5, 5) && seen.size() == 1 &&
                  seen[0] == std::pair<std::uint32_t, std::uint32_t>{0x12, 0x403},
              "bitmap mouse up sends 0x12 with its id (0x41b4e0)");
        seen.clear();
        check(!tab->mouse_up(500, 500) && seen.empty(),
              "a click outside the rect sends nothing");

        seen.clear();
        (void)button->mouse_down(5, 5);
        (void)button->mouse_up(5, 5);
        check(seen.size() == 1 &&
                  seen[0] == std::pair<std::uint32_t, std::uint32_t>{0x15, 0x402},
              "button release over it sends 0x15 with its id (0x42c076)");
        seen.clear();
        (void)button->mouse_down(5, 5);
        (void)button->mouse_up(50, 50);
        check(seen.empty() && button->state().bitmap() == 10,
              "button release outside sends nothing and returns to up");

        seen.clear();
        check(catcher->mouse_down(1, 1) && seen.size() == 1 &&
                  seen[0] == std::pair<std::uint32_t, std::uint32_t>{0x19, 0x404},
              "catcher mouse down sends 0x19 (0x42fb20)");
        seen.clear();
        check(catcher->mouse_up(1, 1) && seen.size() == 1 &&
                  seen[0] == std::pair<std::uint32_t, std::uint32_t>{0x1a, 0x404},
              "catcher mouse up sends 0x1a (0x42fb60)");

        // +0x04 visits own handler, last child, then first child.
        seen.clear();
        check(root.event_down(0x77, 0, 0), "event_down reaches the root");
        check(!seen.empty() && seen.front() ==
                  std::pair<std::uint32_t, std::uint32_t>{0x77, 0},
              "event_down runs the root's own handler first (0x4192c0)");
    }

    // --- Request bubbling (0x419430) --------------------------------------
    // The +4 chain asks the previous sibling before the shared parent.
    {
        Widget root(WidgetClass::panel, 0x500, {0, 0, 640, 480}, 0);
        std::vector<std::string> order;
        root.set_request_handler(
            [&order](std::uint32_t kind, std::uint32_t, std::uintptr_t& out) {
                order.push_back("root");
                out = kind;
                return false;
            });
        auto a = std::make_unique<Widget>(WidgetClass::panel, 0x501,
                                         WidgetRect{0, 0, 10, 10}, 1);
        auto b = std::make_unique<Widget>(WidgetClass::panel, 0x502,
                                         WidgetRect{0, 0, 10, 10}, 2);
        a->set_request_handler(
            [&order](std::uint32_t, std::uint32_t, std::uintptr_t&) {
                order.push_back("a");
                return false;
            });
        b->set_request_handler(
            [&order](std::uint32_t, std::uint32_t, std::uintptr_t&) {
                order.push_back("b");
                return false;
            });
        (void)root.add_child(std::move(a));
        Widget& b_ref = root.add_child(std::move(b));

        std::uintptr_t out = 0;
        check(!b_ref.request(5, 0, out), "an unclaimed request returns false");
        check(order == std::vector<std::string>{"b", "a", "root"},
              "request order is self, previous sibling, then parent (0x419430)");
    }

    if (failures != 0) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "All widget tests passed\n";
    return 0;
}
