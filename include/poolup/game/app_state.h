#ifndef POOLUP_GAME_APP_STATE_H
#define POOLUP_GAME_APP_STATE_H

// ============================================================================
// Application state driven by the event handler 0x40a4a0.
//
// The main window keeps the fields below; 0x40a4a0 mutates them and asks for
// screen changes through 0x42af50. The routing itself (which event reaches
// which case) is recorded in app_events.h. The menu-tab / catcher widget-tree
// events (0x12 with id 0x311c, 0x1a with id 0x3118) stay in the menu code:
// they manipulate the active screen's widget tree, not this state.
//
// Field offsets are the main window's (0x409e80):
//   +0xe4 one-player flag (dispatch object +0x54)
//   +0xe5 music enabled   (+0x55)
//   +0xe6 effects enabled (+0x56)
//   +0xf0 cursor hide counter (+0x60)
//   +0x1f0 rank count, +0x1f4 ranks (+0x1f0/+0x1f4)
//   +0x204 pending Hall-of-Fame rank
//   +0x68 / +0x6c stored arguments (events 0x65/0x66)
// ============================================================================

#include <array>
#include <cstdint>

namespace poolup::game::app {

// Services the original performs through the main window / application
// object. A host (the core stub or a test) supplies them.
class AppHost {
public:
    virtual ~AppHost() = default;

    // 0x42af50(class key, id, 0).
    virtual void open_screen(std::uint32_t screen_id) = 0;
    // Active screen widget: id at +0x44, class tag at +0x40.
    [[nodiscard]] virtual std::uint32_t active_screen_id() const = 0;
    [[nodiscard]] virtual std::uint32_t active_screen_tag() const = 0;

    // Music object +0x58 (0x418940 to load/play, 0x418ef0(1) to loop,
    // 0x418e60(0,0,0) to start).
    virtual void play_music(std::uint32_t rwav_id) = 0;
    virtual void restart_music() = 0;
    virtual void release_music() = 0;
    virtual void stop_all_sound() = 0;  // 0x419000
    // 0x409330: the active game screen re-reads the music/effects settings.
    virtual void apply_game_sound_settings() = 0;
    // 0x418fd0() + 0x418f20(4, 0), the sound system reinitialization of
    // event 0x64 when the global sound object count is below 4.
    virtual void reset_sound() = 0;

    // Cursor: ShowCursor (0x451450/0x451454) and 0x42df80.
    virtual void show_cursor(bool show) = 0;
    virtual void set_cursor(std::uint32_t cursor_id) = 0;

    // Application vtable +0x9c.
    virtual void quit() = 0;
};

class AppState {
public:
    // 0x40a4a0 for one event. Returns true when the handler handled it
    // (al = 1), false for the default case 0x40ad2d.
    bool dispatch(std::uint32_t event, std::uint32_t arg1,
                  std::uint32_t arg2, AppHost& host);

    // 0x62 inserts a rank: every stored rank >= value grows by one, then the
    // value is appended. 0x63 stores the pending rank, 0x5b clears the list.
    void push_rank(std::uint32_t rank) noexcept;

    [[nodiscard]] bool one_player() const noexcept { return one_player_; }
    void set_one_player(bool value) noexcept { one_player_ = value; }
    [[nodiscard]] bool music_enabled() const noexcept { return music_enabled_; }
    void set_music_enabled(bool value) noexcept { music_enabled_ = value; }
    [[nodiscard]] bool effects_enabled() const noexcept {
        return effects_enabled_;
    }
    void set_effects_enabled(bool value) noexcept { effects_enabled_ = value; }

    // The host owns the music object; this mirrors its release so 0x58 can
    // create it again.
    void release_music_object() noexcept { music_object_ = false; }

    [[nodiscard]] int cursor_hide_count() const noexcept {
        return cursor_hide_count_;
    }
    [[nodiscard]] int rank_count() const noexcept { return rank_count_; }
    [[nodiscard]] std::uint32_t rank(int index) const noexcept {
        return ranks_[static_cast<std::size_t>(index)];
    }
    [[nodiscard]] std::uint32_t pending_rank() const noexcept {
        return pending_rank_;
    }
    [[nodiscard]] std::uint32_t stored_68() const noexcept { return stored_68_; }
    [[nodiscard]] std::uint32_t stored_6c() const noexcept { return stored_6c_; }
    [[nodiscard]] std::uint32_t music_index() const noexcept {
        return music_index_;
    }
    void set_music_index(std::uint32_t index) noexcept { music_index_ = index; }
    [[nodiscard]] bool music_object() const noexcept { return music_object_; }

private:
    bool dispatch_item(std::uint16_t id, AppHost& host);
    bool music_toggle(std::uint32_t item_id, AppHost& host);

    bool one_player_ = true;       // +0xe4
    bool music_enabled_ = true;    // +0xe5
    bool effects_enabled_ = true;  // +0xe6
    int cursor_hide_count_ = 0;    // +0xf0

    static constexpr int kMaxRanks = 8;
    int rank_count_ = 0;  // +0x1f0
    std::array<std::uint32_t, kMaxRanks> ranks_{};  // +0x1f4
    std::uint32_t pending_rank_ = 0;                // +0x204
    std::uint32_t stored_68_ = 0;
    std::uint32_t stored_6c_ = 0;

    bool music_object_ = false;   // +0x58 != 0
    std::uint32_t music_index_ = 0;  // +0x5c
};

} // namespace poolup::game::app

#endif // POOLUP_GAME_APP_STATE_H
