#ifndef POOLUP_GAME_WIDGET_H
#define POOLUP_GAME_WIDGET_H

// ============================================================================
// Widget tree — port of the framework shared by the original screens.
//
// FUN_00419530 @0x419530 — constructor: rect +0x14 (left), +0x18 (top),
//                          +0x1c (right), +0x20 (bottom), layer +0x34,
//                          visible +0x38, class tag +0x40, id +0x44,
//                          cursor +0x48.
// FUN_004191e0 @0x4191e0 — parent: walk the previous siblings (+0x4) until a
//                          node whose first child (+0xc) is the walked node.
// FUN_0041a260 @0x41a260 — add child: unlink it, then insert. A child whose
//                          layer is not above the first child is prepended
//                          (FUN_00419240 @0x419240); otherwise
//                          FUN_0041a200 @0x41a200 inserts it after the last
//                          sibling whose layer is lower (FUN_00419200
//                          @0x419200). The child list is ascending by layer
//                          and a new node goes before the nodes of its own
//                          layer, so equal-layer siblings are painted newest
//                          first and older siblings end up on top.
// FUN_0041a440 @0x41a440 — find by id: self, first child, next sibling.
// FUN_00419fb0 @0x419fb0 — absolute rect: own rect plus the left/top offsets
//                          of every ancestor.
// FUN_0041a480 @0x41a480 — hit test: later siblings first (topmost), then the
//                          first child list in reverse order, then self;
//                          invisible subtrees are skipped. FUN_0040b5a0 gates
//                          a subtree through a screen-specific check that is
//                          not modelled here.
// FUN_0041a8c0 @0x41a8c0 — set visibility (+0x38); the redraw side effects
//                          belong to the host.
// FUN_00419600 @0x419600 — paint: self, then the child list, then the next
//                          sibling when the caller asks for it. The visitor
//                          below reproduces that order and skips invisible
//                          subtrees.
// FUN_0041b620 @0x41b620 — base constructor of every widget class.
// FUN_0041b070 @0x41b070 — bitmap widget: bitmap object +0x6c, source
//                          offsets +0x74/+0x76, frame index +0x78.
// FUN_0041b260 @0x41b260 — bitmap paint. FUN_0041b1a0 @0x41b1a0 selects the
//                          bitmap object (+0x6c); a widget that keeps the
//                          states in frames of one bitmap selects an index
//                          (+0x78) instead (FUN_0041e220), which the menu
//                          buttons do not use.
//
// Button state machine of FUN_0042b7e0 @0x42b7e0 (constructor), FUN_0042b9c0
// @0x42b9c0 (state bitmaps and the frame flag +0x83), FUN_0042bad0 @0x42bad0
// (hover enter/leave), FUN_0042bbc0 @0x42bbc0 (mouse down), FUN_0042bf30
// @0x42bf30 (mouse up) and FUN_0042ba60 @0x42ba60 (replace a state bitmap).
// The state bitmap fields are +0x84 up, +0x88 pressed, +0x8c highlight and
// +0x90 hover. Hover enter selects +0x90 and does nothing when it is 0; hover
// leave selects +0x84. Mouse down selects +0x88. Mouse up over the button
// selects +0x90 when present, else +0x8c, else +0x84; outside it selects
// +0x84. The panel items pass 0 as +0x90, so they have no hover bitmap and
// the highlight bitmap appears only after a click (FUN_00413460).
// ============================================================================

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace poolup::game {

// tagRECT of the original; right and bottom are exclusive.
struct WidgetRect {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;

    [[nodiscard]] int width() const noexcept { return right - left; }
    [[nodiscard]] int height() const noexcept { return bottom - top; }
    [[nodiscard]] bool empty() const noexcept {
        return right <= left || bottom <= top;
    }
    [[nodiscard]] bool contains(int x, int y) const noexcept {
        return x >= left && x < right && y >= top && y < bottom;
    }
};

// Class tags stored at +0x40.
enum class WidgetClass : std::uint32_t {
    bitmap = 0x7043,    // FUN_0041af70 / FUN_0041b070
    panel = 0x464d,     // FUN_00413460
    button = 0x6243,    // FUN_0042b7e0 / FUN_0042b570
    catcher = 0x4873,   // FUN_0042fa80
};

class Widget {
public:
    Widget(WidgetClass widget_class, std::uint16_t id, WidgetRect rect,
           int layer);
    virtual ~Widget() = default;

    Widget(const Widget&) = delete;
    Widget& operator=(const Widget&) = delete;
    Widget(Widget&&) = delete;
    Widget& operator=(Widget&&) = delete;

    [[nodiscard]] WidgetClass widget_class() const noexcept {
        return widget_class_;
    }
    [[nodiscard]] std::uint16_t id() const noexcept { return id_; }
    [[nodiscard]] int layer() const noexcept { return layer_; }
    [[nodiscard]] const WidgetRect& rect() const noexcept { return rect_; }
    [[nodiscard]] bool visible() const noexcept { return visible_; }
    void set_visible(bool visible) noexcept { visible_ = visible; }

    // +0x48 of the original, read by FUN_00419dd0 (WM_SETCURSOR).
    [[nodiscard]] int cursor_id() const noexcept { return cursor_id_; }
    void set_cursor_id(int id) noexcept { cursor_id_ = id; }

    [[nodiscard]] Widget* parent() const noexcept { return parent_; }
    [[nodiscard]] const std::vector<std::unique_ptr<Widget>>& children()
        const noexcept {
        return children_;
    }

    // FUN_0041a260: takes ownership and returns the inserted child.
    Widget& add_child(std::unique_ptr<Widget> child);
    // Unlinks and returns a child, or nullptr when it is not a child.
    std::unique_ptr<Widget> remove_child(Widget* child);

    // FUN_0041a440: depth-first in paint order (self, children front to back).
    [[nodiscard]] Widget* find(std::uint16_t id) noexcept;
    [[nodiscard]] const Widget* find(std::uint16_t id) const noexcept;

    // FUN_00419fb0: own rect moved by every ancestor offset.
    [[nodiscard]] WidgetRect absolute_rect() const noexcept;

    // FUN_0041a480: topmost widget at the framebuffer point, or nullptr.
    [[nodiscard]] Widget* hit_test(int x, int y) noexcept;

    // Event chain: 0x4192c0 (+0x04), 0x419330 (+0x08), 0x419390 (+0x0c).
    // Nodes form a first-child/next-sibling list; with the children kept in
    // layer order, the first child is children().front() and the last is
    // children().back(). The own handler is vtable +0x1c.
    virtual bool on_event(std::uint32_t event, std::uint32_t arg1,
                          std::uint32_t arg2);
    // Port hook for the root widget's application handler (0x40a4a0).
    using EventHandler =
        std::function<bool(std::uint32_t, std::uint32_t, std::uint32_t)>;
    void set_event_handler(EventHandler handler) {
        event_handler_ = std::move(handler);
    }
    bool event_down(std::uint32_t event, std::uint32_t arg1,
                    std::uint32_t arg2);  // +0x04
    bool event_up(std::uint32_t event, std::uint32_t arg1,
                  std::uint32_t arg2);  // +0x08
    bool event_dispatch(std::uint32_t event, std::uint32_t arg1,
                        std::uint32_t arg2);  // +0x0c

    // Request bubbling, 0x419430: a node's handler (+0x20) may claim the
    // request; otherwise it goes to the previous sink sibling, or to the
    // parent for the first child (0x419240 links the sink tree). `out` is the
    // dword the handler writes (a pointer in the original, hence uintptr_t).
    virtual bool on_request(std::uint32_t kind, std::uint32_t arg1,
                            std::uintptr_t& out);
    bool request(std::uint32_t kind, std::uint32_t arg1, std::uintptr_t& out);
    using RequestHandler =
        std::function<bool(std::uint32_t, std::uint32_t, std::uintptr_t&)>;
    void set_request_handler(RequestHandler handler) {
        request_handler_ = std::move(handler);
    }

    // Mouse slots +0x84 (down) and +0x88 (up), delivered to the widget under
    // the cursor. Return true when the widget consumed the message.
    virtual bool mouse_down(int x, int y);
    virtual bool mouse_up(int x, int y);

    // FUN_00419600: self, then each child in list order. Hidden nodes and
    // their subtrees are not visited.
    void visit_paint_order(const std::function<void(const Widget&)>& visit)
        const;

    // Bitmap that FUN_0041b260 would paint for the node: 0 when the node has
    // no bitmap (plain widgets and a panel, whose +0x6c skips its own art).
    [[nodiscard]] virtual std::uint16_t paint_bitmap() const noexcept {
        return 0;
    }
    // Bitmap origin offsets: the destination is absolute_rect().left/top and
    // the source origin is absolute left/top minus these values.
    [[nodiscard]] virtual int paint_source_x() const noexcept { return 0; }
    [[nodiscard]] virtual int paint_source_y() const noexcept { return 0; }

    // Replaces the geometry; used by the constructors of the original, which
    // set the fields once.
    void set_rect(WidgetRect rect) noexcept { rect_ = rect; }

private:
    // +8 when the node has children, otherwise the next sibling.
    [[nodiscard]] Widget* next_sibling() noexcept;
    // +4: the previous sibling, or the parent for the first child.
    [[nodiscard]] Widget* previous_sink() noexcept;

    WidgetClass widget_class_;
    std::uint16_t id_;
    WidgetRect rect_;
    int layer_;
    bool visible_ = true;  // +0x38
    int cursor_id_ = 0;    // +0x48
    Widget* parent_ = nullptr;
    std::vector<std::unique_ptr<Widget>> children_;  // +0xc, +0x8
    EventHandler event_handler_{};  // port hook for the root's app handler
    RequestHandler request_handler_{};  // port hook for the root's requests
};

// Bitmap widget (FUN_0041b070): paints bitmap_id (+0x6c) with its source
// origin at absolute_rect().left/top minus (source_x, source_y).
class BitmapWidget : public Widget {
public:
    BitmapWidget(std::uint16_t id, std::uint16_t bitmap_id, WidgetRect rect,
                 int layer, int source_x = 0, int source_y = 0);

    [[nodiscard]] std::uint16_t bitmap_id() const noexcept { return bitmap_id_; }
    void set_bitmap_id(std::uint16_t id) noexcept { bitmap_id_ = id; }

    // +0x6c: 1 for the panel, which paints only its children.
    [[nodiscard]] bool skip_bitmap() const noexcept { return skip_bitmap_; }
    void set_skip_bitmap(bool skip) noexcept { skip_bitmap_ = skip; }

    [[nodiscard]] std::uint16_t paint_bitmap() const noexcept override {
        return skip_bitmap_ ? 0 : bitmap_id_;
    }
    [[nodiscard]] int paint_source_x() const noexcept override {
        return source_x_;
    }
    [[nodiscard]] int paint_source_y() const noexcept override {
        return source_y_;
    }

    // vtable +0x84 / +0x88: clicks send events 0x11 / 0x12 with the widget id.
    bool mouse_down(int x, int y) override;
    bool mouse_up(int x, int y) override;

private:
    std::uint16_t bitmap_id_;
    bool skip_bitmap_ = false;
    int source_x_ = 0;
    int source_y_ = 0;
};

// The four bitmap ids of a button (+0x84 up, +0x88 pressed, +0x8c highlight,
// +0x90 hover); 0 when the state has no bitmap.
struct ButtonBitmaps {
    std::uint16_t up = 0;         // +0x84
    std::uint16_t pressed = 0;    // +0x88
    std::uint16_t highlight = 0;  // +0x8c
    std::uint16_t hover = 0;      // +0x90
};

// Visual state of one button (FUN_0042b7e0, FUN_0042b9c0, FUN_0042bad0,
// FUN_0042bbc0, FUN_0042bf30).
class ButtonState {
public:
    // +0x84 .. +0x90. Replacing the set keeps the selected slot, as
    // FUN_0042ba60 replaces the object behind it.
    void set_bitmaps(ButtonBitmaps bitmaps) noexcept { bitmaps_ = bitmaps; }
    [[nodiscard]] const ButtonBitmaps& bitmaps() const noexcept {
        return bitmaps_;
    }

    void set_checked(bool checked) noexcept { checked_ = checked; }  // +0xa8
    [[nodiscard]] bool checked() const noexcept { return checked_; }

    // FUN_0042bad0: enter selects +0x90 when present, leave selects +0x84.
    void hover_enter() noexcept;
    void hover_leave() noexcept;
    [[nodiscard]] bool hovered() const noexcept { return hovered_; }

    // FUN_0042bbc0: selects +0x88 when present.
    void mouse_down() noexcept;
    // FUN_0042bf30: over selects +0x90, else +0x8c, else +0x84; outside +0x84.
    void mouse_up(bool over_button) noexcept;
    [[nodiscard]] bool pressed() const noexcept { return pressed_; }

    // FUN_0042b9c0: +0x83, set when pressed, highlight and hover each equal
    // up or are 0, so the states share one bitmap object and use frames.
    [[nodiscard]] bool uses_frames() const noexcept;

    // The bitmap object selected by the state machine. Starts at up.
    [[nodiscard]] std::uint16_t bitmap() const noexcept;

    enum class Slot { up, pressed, highlight, hover };
    [[nodiscard]] Slot slot() const noexcept { return slot_; }

private:
    ButtonBitmaps bitmaps_{};
    Slot slot_ = Slot::up;
    bool checked_ = false;   // +0xa8
    bool hovered_ = false;   // +0x81
    bool pressed_ = false;   // +0x80
};

// Button widget of FUN_0042b7e0. The source row +0x76 makes each menu item
// paint a horizontal slice of the shared menu bitmap.
class ButtonWidget : public Widget {
public:
    ButtonWidget(std::uint16_t id, ButtonBitmaps bitmaps, WidgetRect rect,
                 int layer);

    [[nodiscard]] ButtonState& state() noexcept { return state_; }
    [[nodiscard]] const ButtonState& state() const noexcept { return state_; }

    void set_source_y(int y) noexcept { source_y_ = y; }

    [[nodiscard]] std::uint16_t paint_bitmap() const noexcept override {
        return state_.bitmap();
    }
    [[nodiscard]] int paint_source_y() const noexcept override {
        return source_y_;
    }

    // vtable +0x84 / +0x88: press state, and a release over the button sends
    // event 0x15 with its id.
    bool mouse_down(int x, int y) override;
    bool mouse_up(int x, int y) override;

private:
    ButtonState state_{};
    int source_y_ = 0;
};

// Catcher widget (FUN_0042fa80, class tag 0x4873): full-screen invisible click
// target. Mouse down sends event 0x19 (0x42fb20), mouse up sends 0x1a
// (0x42fb60), both with the widget id.
class CatcherWidget : public Widget {
public:
    CatcherWidget(std::uint16_t id, WidgetRect rect, int layer);

    bool mouse_down(int x, int y) override;
    bool mouse_up(int x, int y) override;
};

} // namespace poolup::game

#endif // POOLUP_GAME_WIDGET_H
