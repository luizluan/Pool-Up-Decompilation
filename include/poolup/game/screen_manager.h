#ifndef POOLUP_GAME_SCREEN_MANAGER_H
#define POOLUP_GAME_SCREEN_MANAGER_H

#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>

namespace poolup::game::screens {

using ScreenId = std::uint32_t;
inline constexpr std::uint32_t kWaitCursor = 0x7f02;

// Recovered screen lifecycle hooks. The virtual operations correspond to the
// original slots; concrete screen behavior remains in the screen classes.
class ScreenObject {
public:
    explicit ScreenObject(ScreenId id) noexcept : id_(id) {}
    virtual ~ScreenObject() = default;

    ScreenObject(const ScreenObject&) = delete;
    ScreenObject& operator=(const ScreenObject&) = delete;

    [[nodiscard]] ScreenId id() const noexcept { return id_; }
    [[nodiscard]] bool flag_6d() const noexcept { return flag_6d_; }
    [[nodiscard]] bool flag_6e() const noexcept { return flag_6e_; }
    void set_flag_6d(bool value) noexcept { flag_6d_ = value; }
    void set_flag_6e(bool value) noexcept { flag_6e_ = value; }

    // 0x40b5a0/0x4191e0 decides this using the visible flag (+0x38) and the
    // widget ancestry. A concrete screen supplies that recovered tree result.
    [[nodiscard]] virtual bool invalidation_needed() const noexcept = 0;

    virtual void prepare_to_leave() = 0;             // vtable +0xb0
    // 0x409e40 (vtable +0xb4): the generic activation. It does nothing unless
    // both +0x6d and +0x6e are set; then it clears +0x6e, publishes itself as
    // the activating screen (0x46ab18), runs first_activation() (+0xa0) and
    // restores the previous value. A screen may extend it.
    virtual void activate();
    // vtable +0xa0: per-screen activation work run by activate().
    virtual void first_activation() {}
    virtual void set_visible(bool visible, int arg) = 0; // vtable +0x7c
    virtual void invalidate() = 0;                   // vtable +0x20
    virtual void paint() = 0;                        // vtable +0x50
    virtual void cleanup_before_destroy() = 0;       // vtable +0xa8
    virtual void destroy_slot() = 0;                 // vtable +0xac
    virtual void release_components() = 0;            // 0x419280 on 3 lists

    // 0x46ab18: the screen whose +0xa0 hook is running, or nullptr.
    [[nodiscard]] static ScreenObject* activating_screen() noexcept {
        return activating_;
    }

private:
    ScreenId id_;
    bool flag_6d_ = false;
    bool flag_6e_ = false;
    static ScreenObject* activating_;  // 0x46ab18
};

class ScreenManager {
public:
    using Factory = std::function<std::unique_ptr<ScreenObject>(
        std::uint32_t class_key, ScreenId id, ScreenManager& owner,
        std::uint32_t flags)>;
    using CursorSetter = std::function<void(std::uint32_t cursor_id)>;

    explicit ScreenManager(CursorSetter set_cursor = {});

    // Registers a screen made by the owning host/factory. Duplicate IDs are
    // rejected instead of replacing a live object.
    [[nodiscard]] bool register_screen(std::unique_ptr<ScreenObject> screen);

    // 0x42af50: lookup, optionally create, restore cursor, then show.
    [[nodiscard]] ScreenObject* open(std::uint32_t class_key, ScreenId id,
                                     bool force_transition,
                                     const Factory& factory);

    // 0x42b0a0: manager-owned lifecycle dispatch for an existing screen.
    [[nodiscard]] bool show(ScreenId id, bool transition);

    // 0x42b030. cleanup=true destroys the screen; false releases its three
    // child lists while keeping the screen object registered.
    void cleanup(ScreenId id, bool destroy);

    void set_mode_flag(bool value) noexcept { mode_flag_ = value; }
    [[nodiscard]] bool mode_flag() const noexcept { return mode_flag_; }
    [[nodiscard]] ScreenObject* active_screen() const noexcept { return active_; }
    [[nodiscard]] ScreenObject* find(ScreenId id) const noexcept;

private:
    CursorSetter set_cursor_;
    bool mode_flag_ = false; // manager +0x70
    ScreenObject* active_ = nullptr; // manager +0x6c
    std::unordered_map<ScreenId, std::unique_ptr<ScreenObject>> screens_;
};

} // namespace poolup::game::screens

#endif // POOLUP_GAME_SCREEN_MANAGER_H
