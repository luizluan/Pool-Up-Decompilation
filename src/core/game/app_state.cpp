#include <poolup/game/app_state.h>

namespace poolup::game::app {
namespace {

// Screen requests of 0x40a4a0.
constexpr std::uint32_t kGameScreen = 0x2000;
constexpr std::uint32_t kAboutScreen = 0x2001;
constexpr std::uint32_t kHallOfFameScreen = 0x2006;
constexpr std::uint32_t kIntroScreen = 0x2007;
constexpr std::uint32_t kWedstrijdScreen = 0x2008;
constexpr std::uint32_t kControlsScreen = 0x2009;
constexpr std::uint32_t kFurnitureScreen = 0x200a;

// Widget class tags checked before a screen request (0x40a619 .. 0x40a811).
constexpr std::uint32_t kFurnitureTag = 0x7550;
constexpr std::uint32_t kHallOfFameTag = 0x7350;
constexpr std::uint32_t kWedstrijdTag = 0x696e;
constexpr std::uint32_t kControlsTag = 0x6350;
constexpr std::uint32_t kAboutTag = 0x6372;

// Music ids: 6001 introloo for the intro, 6000 + index elsewhere.
constexpr std::uint32_t kIntroMusic = 0x1771;
constexpr std::uint32_t kMenuMusic = 0x1770;

} // namespace

// FUN_0040a4a0 case bodies, byte table 0x40ad94, jump table 0x40ad44.
bool AppState::dispatch(std::uint32_t event, std::uint32_t arg1,
                        std::uint32_t arg2, AppHost& host) {
    (void)arg2;
    switch (event) {
    case 0x15:  // 0x40a5ec: item dispatch
        return dispatch_item(static_cast<std::uint16_t>(arg1), host);
    case 0x4e:  // 0x40a512
    case 0x5d:  // 0x40a512
        host.open_screen(kHallOfFameScreen);
        return true;
    case 0x50:  // 0x40aa8d: replace the music object and play arg1
        host.release_music();
        music_object_ = false;
        if (!music_enabled_) return true;
        music_index_ = 0;
        music_object_ = true;
        host.play_music(arg1);
        return true;
    case 0x56:  // 0x40abcf: hide counter
        if (cursor_hide_count_ == 0) {
            // 0x451450(0) and 0x451454(0) - both cursor-hiding calls.
            host.show_cursor(false);
        }
        ++cursor_hide_count_;
        return true;
    case 0x57:  // 0x40ab9a: show counter
        --cursor_hide_count_;
        if (cursor_hide_count_ == 0) {
            host.show_cursor(true);   // 0x451454(1)
            host.set_cursor(0);       // 0x42df80(0)
        }
        return true;
    case 0x58:  // 0x40aa2a: play the screen's track when none is playing
        if (!music_enabled_ || music_object_) return true;
        music_index_ = 0;
        music_object_ = true;
        host.play_music(arg1 == kIntroScreen ? kIntroMusic
                                             : kMenuMusic + music_index_);
        return true;
    case 0x59:  // 0x40a4dc: 0x42e610(0) releases registered objects first
        host.open_screen(kGameScreen);
        return true;
    case 0x5b:  // 0x40a98d
        rank_count_ = 0;
        return true;
    case 0x5e:  // 0x40a53d
        host.open_screen(kWedstrijdScreen);
        return true;
    case 0x5f:  // 0x40a569
        host.open_screen(kControlsScreen);
        return true;
    case 0x60:  // 0x40a595
        host.open_screen(kAboutScreen);
        return true;
    case 0x61:  // 0x40a5c0
        host.open_screen(kFurnitureScreen);
        return true;
    case 0x62:  // 0x40a9ad
        push_rank(arg1);
        return true;
    case 0x63:  // 0x40aa0a
        pending_rank_ = arg1;
        return true;
    case 0x64:  // 0x40ab14
        // 0x419000 stops the sound; the music object is released; when the
        // global sound object count is below 4, 0x418fd0/0x418f20(4,0)
        // reinitialize it (inside reset_sound).
        host.stop_all_sound();
        host.release_music();
        music_object_ = false;
        host.reset_sound();
        return true;
    case 0x65:  // 0x40ab60
        stored_68_ = arg1;
        return true;
    case 0x66:  // 0x40ab7d
        stored_6c_ = arg1;
        return true;
    default:
        // 0x40ad2d: every other event in 0x12..0x66 is not handled here.
        // 0x12 and 0x1a are widget-tree events of the menu code.
        return false;
    }
}

// FUN_0040a4a0, event 0x15, byte table 0x40ae18, jump table 0x40adec.
bool AppState::dispatch_item(std::uint16_t id, AppHost& host) {
    switch (id) {
    case 0x3144:  // 0x40a60e
        if (host.active_screen_tag() == kFurnitureTag) return true;
        return dispatch(0x61, 0, 0, host);
    case 0x314c:  // 0x40a6fe: New Game
        one_player_ = true;
        host.open_screen(kGameScreen);
        return true;
    case 0x314e:  // 0x40a649: Hall of Fame
        if (host.active_screen_tag() == kHallOfFameTag) return true;
        return dispatch(0x5d, 0, 0, host);
    case 0x314f:  // 0x40a684: Wedstrijd
        if (host.active_screen_tag() == kWedstrijdTag) return true;
        return dispatch(0x5e, 0, 0, host);
    case 0x3150:  // 0x40a6bf: Controls
        if (host.active_screen_tag() == kControlsTag) return true;
        return dispatch(0x5f, 0, 0, host);
    case 0x3151:  // 0x40a6fa: 1 Player
        one_player_ = true;
        host.open_screen(kGameScreen);
        return true;
    case 0x3152:  // 0x40a729: 2 Players
        one_player_ = false;
        host.open_screen(kGameScreen);
        return true;
    case 0x3153:  // 0x40a759: effects
    case 0x3154:  // 0x40a759: music
        return music_toggle(id, host);
    case 0x3155:  // 0x40a806: About
        if (host.active_screen_tag() == kAboutTag) return true;
        return dispatch(0x60, 0, 0, host);
    case 0x3156:  // 0x40a841: application vtable +0x9c
        host.quit();
        return true;
    default:
        return false;
    }
}

// 0x40a759: toggles music (+0xe5) or effects (+0xe6), then refreshes the
// active game screen's sound (0x409330), stops all sound when music is off,
// or restarts the playing music after a music toggle.
bool AppState::music_toggle(std::uint32_t item_id, AppHost& host) {
    if (item_id == 0x3154) {
        music_enabled_ = !music_enabled_;
    } else if (item_id == 0x3153) {
        effects_enabled_ = !effects_enabled_;
    }
    if (host.active_screen_id() == kGameScreen) {
        host.apply_game_sound_settings();
        return true;
    }
    if (!music_enabled_) {
        host.stop_all_sound();
        return true;
    }
    if (item_id != 0x3154) return true;
    if (!music_object_) return true;
    host.restart_music();
    return true;
}

// 0x40a9ad: ranks >= the new one grow by one, then it is appended.
void AppState::push_rank(std::uint32_t rank) noexcept {
    for (int i = 0; i < rank_count_; ++i) {
        if (ranks_[static_cast<std::size_t>(i)] >= rank) {
            ++ranks_[static_cast<std::size_t>(i)];
        }
    }
    if (rank_count_ < kMaxRanks) {
        ranks_[static_cast<std::size_t>(rank_count_)] = rank;
        ++rank_count_;
    }
}

} // namespace poolup::game::app
