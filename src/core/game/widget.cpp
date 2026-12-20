#include <poolup/game/widget.h>

#include <algorithm>
#include <cstddef>
#include <exception>

namespace poolup::game {

// FUN_00419530 @0x419530.
Widget::Widget(WidgetClass widget_class, std::uint16_t id, WidgetRect rect,
               int layer)
    : widget_class_(widget_class),
      id_(id),
      rect_(rect),
      layer_(layer) {}

// FUN_0041a260 @0x41a260 and FUN_0041a200 @0x41a200: the child list is
// ascending by layer and a new child goes before the nodes of its own layer.
// The first child is the one painted first, so equal-layer children are
// newest first and older siblings end up on top (FUN_00419600).
Widget& Widget::add_child(std::unique_ptr<Widget> child) {
    if (!child) {
        // The constructors of the original always pass a live object; the
        // reference return type has no empty state.
        std::terminate();
    }
    if (child->parent_) {
        (void)child->parent_->remove_child(child.get());
    }
    Widget* raw = child.get();
    const auto position = std::find_if(
        children_.begin(), children_.end(),
        [layer = child->layer()](const std::unique_ptr<Widget>& node) {
            return node->layer() >= layer;
        });
    children_.insert(position, std::move(child));
    raw->parent_ = this;
    return *raw;
}

std::unique_ptr<Widget> Widget::remove_child(Widget* child) {
    const auto position =
        std::find_if(children_.begin(), children_.end(),
                     [child](const std::unique_ptr<Widget>& node) {
                         return node.get() == child;
                     });
    if (position == children_.end()) {
        return nullptr;
    }
    std::unique_ptr<Widget> removed = std::move(*position);
    children_.erase(position);
    removed->parent_ = nullptr;
    return removed;
}

// FUN_0041a440 @0x41a440: self, first child, next sibling.
Widget* Widget::find(std::uint16_t id) noexcept {
    if (id_ == id) {
        return this;
    }
    for (const auto& child : children_) {
        if (Widget* found = child->find(id)) {
            return found;
        }
    }
    return nullptr;
}

const Widget* Widget::find(std::uint16_t id) const noexcept {
    if (id_ == id) {
        return this;
    }
    for (const auto& child : children_) {
        if (const Widget* found = child->find(id)) {
            return found;
        }
    }
    return nullptr;
}

// FUN_00419fb0 @0x419fb0: own rect plus the left/top offsets of the ancestors.
WidgetRect Widget::absolute_rect() const noexcept {
    WidgetRect rect = rect_;
    for (const Widget* node = parent_; node != nullptr; node = node->parent_) {
        rect.left += node->rect_.left;
        rect.right += node->rect_.left;
        rect.top += node->rect_.top;
        rect.bottom += node->rect_.top;
    }
    return rect;
}

// FUN_0041a480 @0x41a480: the highest node wins. The next sibling is tested
// before the node itself, so walking the child list backwards gives the same
// order without a sibling chain.
Widget* Widget::hit_test(int x, int y) noexcept {
    if (!visible_) {
        return nullptr;
    }
    for (auto child = children_.rbegin(); child != children_.rend(); ++child) {
        if (Widget* hit = (*child)->hit_test(x, y)) {
            return hit;
        }
    }
    return absolute_rect().contains(x, y) ? this : nullptr;
}

// FUN_00419600 @0x419600: self, then every child in list order. A node and
// its subtree are skipped while +0x38 is 0.
void Widget::visit_paint_order(
    const std::function<void(const Widget&)>& visit) const {
    if (!visible_) {
        return;
    }
    visit(*this);
    for (const auto& child : children_) {
        child->visit_paint_order(visit);
    }
}

// +8 of the original: the first child when the node has children, otherwise
// the next sibling. The port keeps the children in layer order.
Widget* Widget::next_sibling() noexcept {
    if (parent_ == nullptr) {
        return nullptr;
    }
    const auto& siblings = parent_->children_;
    for (std::size_t i = 0; i < siblings.size(); ++i) {
        if (siblings[i].get() == this) {
            return i + 1 < siblings.size() ? siblings[i + 1].get() : nullptr;
        }
    }
    return nullptr;
}

// vtable +0x1c, the widget's own event handler. The generic bitmap widget
// handler is 0x41a570; subclasses override what they handle.
bool Widget::on_event(std::uint32_t event, std::uint32_t arg1,
                      std::uint32_t arg2) {
    return event_handler_ ? event_handler_(event, arg1, arg2) : false;
}

// 0x4192c0 (vtable +0x04): own handler, then last child, then first/next.
bool Widget::event_down(std::uint32_t event, std::uint32_t arg1,
                        std::uint32_t arg2) {
    if (on_event(event, arg1, arg2)) {
        return true;
    }
    if (!children_.empty()) {
        if (children_.back()->event_down(event, arg1, arg2)) {
            return true;
        }
        if (children_.front()->event_down(event, arg1, arg2)) {
            return true;
        }
        return false;
    }
    if (Widget* sibling = next_sibling()) {
        return sibling->event_down(event, arg1, arg2);
    }
    return false;
}

// 0x419330 (vtable +0x08): first/next, last child, then own handler.
bool Widget::event_up(std::uint32_t event, std::uint32_t arg1,
                      std::uint32_t arg2) {
    if (!children_.empty()) {
        if (children_.front()->event_up(event, arg1, arg2)) {
            return true;
        }
        if (children_.back()->event_up(event, arg1, arg2)) {
            return true;
        }
    } else if (Widget* sibling = next_sibling()) {
        if (sibling->event_up(event, arg1, arg2)) {
            return true;
        }
    }
    return on_event(event, arg1, arg2);
}

// 0x419390 (vtable +0x0c): own handler, then the owner's +0x0c. The sinks at
// widget+0x4c form their own tree (0x42afe0 links child+0x4c under
// parent+0x4c), so the owner of a sink is the parent widget's sink and the
// dispatch simply climbs the parent chain until the app's handler.
bool Widget::event_dispatch(std::uint32_t event, std::uint32_t arg1,
                            std::uint32_t arg2) {
    if (on_event(event, arg1, arg2)) {
        return true;
    }
    return parent_ != nullptr &&
           parent_->event_dispatch(event, arg1, arg2);
}

bool Widget::mouse_down(int, int) { return false; }

bool Widget::mouse_up(int, int) { return false; }

// +4: previous sibling in the sink tree, or the parent for the first child.
Widget* Widget::previous_sink() noexcept {
    if (parent_ == nullptr) {
        return nullptr;
    }
    const auto& siblings = parent_->children_;
    for (std::size_t i = 0; i < siblings.size(); ++i) {
        if (siblings[i].get() == this) {
            return i == 0 ? parent_ : siblings[i - 1].get();
        }
    }
    return nullptr;
}

// vtable +0x20 for requests. The port root forwards it to the app handler.
bool Widget::on_request(std::uint32_t kind, std::uint32_t arg1,
                        std::uintptr_t& out) {
    return request_handler_ ? request_handler_(kind, arg1, out) : false;
}

// 0x419430: own handler, then the +4 node (0x4191e0 owner chain).
bool Widget::request(std::uint32_t kind, std::uint32_t arg1,
                     std::uintptr_t& out) {
    if (on_request(kind, arg1, out)) {
        return true;
    }
    Widget* previous = previous_sink();
    return previous != nullptr && previous->request(kind, arg1, out);
}

// FUN_0041b070 @0x41b070.
BitmapWidget::BitmapWidget(std::uint16_t id, std::uint16_t bitmap_id,
                           WidgetRect rect, int layer, int source_x,
                           int source_y)
    : Widget(WidgetClass::bitmap, id, rect, layer),
      bitmap_id_(bitmap_id),
      source_x_(source_x),
      source_y_(source_y) {}

// vtable +0x84 (0x41b460) and +0x88 (0x41b4e0) of the bitmap widget: a click
// on the widget sends event 0x11 (down) or 0x12 (up) with its id through the
// event sink at +0x4c, whose +0x0c slot is 0x419390.
bool BitmapWidget::mouse_down(int x, int y) {
    if (!absolute_rect().contains(x, y)) {
        return false;
    }
    event_dispatch(0x11, id(), 0);
    return true;
}

bool BitmapWidget::mouse_up(int x, int y) {
    if (!absolute_rect().contains(x, y)) {
        return false;
    }
    event_dispatch(0x12, id(), 0);
    return true;
}

// FUN_0042b7e0 @0x42b7e0.
ButtonWidget::ButtonWidget(std::uint16_t id, ButtonBitmaps bitmaps,
                           WidgetRect rect, int layer)
    : Widget(WidgetClass::button, id, rect, layer) {
    state_.set_bitmaps(bitmaps);
}

// vtable +0x84 (0x42bbc0): press state. vtable +0x88 (0x42bf30): release
// state, and a release over the button sends event 0x15 with its id
// (0x42c076).
bool ButtonWidget::mouse_down(int x, int y) {
    if (!absolute_rect().contains(x, y)) {
        return false;
    }
    state_.mouse_down();
    return true;
}

bool ButtonWidget::mouse_up(int x, int y) {
    const bool over = absolute_rect().contains(x, y);
    state_.mouse_up(over);
    if (over) {
        event_dispatch(0x15, id(), 0);
    }
    return true;
}

// FUN_0042fa80 @0x42fa80.
CatcherWidget::CatcherWidget(std::uint16_t id, WidgetRect rect, int layer)
    : Widget(WidgetClass::catcher, id, rect, layer) {}

// vtable +0x84 (0x42fb20) and +0x88 (0x42fb60).
bool CatcherWidget::mouse_down(int x, int y) {
    if (!absolute_rect().contains(x, y)) {
        return false;
    }
    event_dispatch(0x19, id(), 0);
    return true;
}

bool CatcherWidget::mouse_up(int x, int y) {
    if (!absolute_rect().contains(x, y)) {
        return false;
    }
    event_dispatch(0x1a, id(), 0);
    return true;
}

// FUN_0042bad0 @0x42bad0.
void ButtonState::hover_enter() noexcept {
    hovered_ = true;
    if (bitmaps_.hover != 0) {
        slot_ = Slot::hover;
    }
}

void ButtonState::hover_leave() noexcept {
    hovered_ = false;
    if (bitmaps_.up != 0) {
        slot_ = Slot::up;
    }
}

// FUN_0042bbc0 @0x42bbc0.
void ButtonState::mouse_down() noexcept {
    pressed_ = true;
    if (bitmaps_.pressed != 0) {
        slot_ = Slot::pressed;
    }
}

// FUN_0042bf30 @0x42bf30.
void ButtonState::mouse_up(bool over_button) noexcept {
    pressed_ = false;
    if (!over_button) {
        if (bitmaps_.up != 0) {
            slot_ = Slot::up;
        }
        return;
    }
    hovered_ = true;
    if (bitmaps_.hover != 0) {
        slot_ = Slot::hover;
    } else if (bitmaps_.highlight != 0) {
        slot_ = Slot::highlight;
    } else if (bitmaps_.up != 0) {
        slot_ = Slot::up;
    }
}

// FUN_0042b9c0 @0x42b9c0.
bool ButtonState::uses_frames() const noexcept {
    const auto equal_or_zero = [up = bitmaps_.up](std::uint16_t value) {
        return value == up || value == 0;
    };
    return equal_or_zero(bitmaps_.pressed) &&
           equal_or_zero(bitmaps_.highlight) &&
           equal_or_zero(bitmaps_.hover);
}

std::uint16_t ButtonState::bitmap() const noexcept {
    switch (slot_) {
    case Slot::pressed:
        return bitmaps_.pressed;
    case Slot::highlight:
        return bitmaps_.highlight;
    case Slot::hover:
        return bitmaps_.hover;
    case Slot::up:
    default:
        return bitmaps_.up;
    }
}

} // namespace poolup::game
