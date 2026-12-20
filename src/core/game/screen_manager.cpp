#include <poolup/game/screen_manager.h>

#include <utility>

namespace poolup::game::screens {

ScreenObject* ScreenObject::activating_ = nullptr;

void ScreenObject::activate() {
    // 0x409e40: both flags must be set; +0x6e is cleared before the hook.
    if (!flag_6d_ || !flag_6e_) return;
    flag_6e_ = false;
    ScreenObject* previous = activating_;
    activating_ = this;
    first_activation();
    activating_ = previous;
}

ScreenManager::ScreenManager(CursorSetter set_cursor)
    : set_cursor_(std::move(set_cursor)) {}

bool ScreenManager::register_screen(std::unique_ptr<ScreenObject> screen) {
    if (!screen || screens_.contains(screen->id())) return false;
    const ScreenId id = screen->id();
    screens_.emplace(id, std::move(screen));
    return true;
}

ScreenObject* ScreenManager::open(std::uint32_t class_key, ScreenId id,
                                  bool force_transition,
                                  const Factory& factory) {
    ScreenObject* target = find(id); // 0x41a440
    if (target == nullptr) {
        if (set_cursor_) set_cursor_(kWaitCursor); // 0x419e30(0x7f02)
        if (active_ != nullptr) active_->prepare_to_leave(); // +0xb0
        std::unique_ptr<ScreenObject> created =
            factory ? factory(class_key, id, *this, 0) : nullptr; // 0x42ad30
        if (set_cursor_) set_cursor_(0); // 0x419e30(0)
        if (!created || created->id() != id || !register_screen(std::move(created))) {
            return nullptr;
        }
        target = find(id);
    }

    const bool transition = force_transition || mode_flag_;
    (void)show(id, transition);
    return target;
}

bool ScreenManager::show(ScreenId id, bool transition) {
    // FUN_0042b0a0: same-ID requests bypass the outgoing branch only.
    ScreenObject* target = find(id);
    if (target == nullptr) return false;

    ScreenObject* outgoing = active_;
    if (outgoing != nullptr && outgoing->id() != target->id()) {
        if (!transition) {
            if (mode_flag_) outgoing->set_visible(false, 0);
        } else if (!outgoing->flag_6d()) {
            if (outgoing->id() != 0) cleanup(outgoing->id(), true);
        } else {
            outgoing->prepare_to_leave();
        }
    }

    active_ = target;
    target->activate();
    target->set_visible(true, 0);
    if (target->invalidation_needed()) target->invalidate();
    target->paint();
    return true;
}

void ScreenManager::cleanup(ScreenId id, bool destroy) {
    // FUN_0042b030: clear active pointer before slot cleanup/destruction.
    const auto found = screens_.find(id);
    if (found == screens_.end()) return;

    ScreenObject* screen = found->second.get();
    if (active_ == screen) active_ = nullptr;
    if (!destroy) {
        screen->release_components();
        return;
    }

    if (!screen->flag_6e()) screen->cleanup_before_destroy();
    screen->destroy_slot();
    screens_.erase(found);
}

ScreenObject* ScreenManager::find(ScreenId id) const noexcept {
    const auto found = screens_.find(id);
    return found == screens_.end() ? nullptr : found->second.get();
}

} // namespace poolup::game::screens
