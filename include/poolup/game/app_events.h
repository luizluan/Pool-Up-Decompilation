#ifndef POOLUP_GAME_APP_EVENTS_H
#define POOLUP_GAME_APP_EVENTS_H

// ============================================================================
// App event routing of 0x40a4a0 (the main window's event handler).
//
// 0x40a4a0 maps event - 0x12 through byte table 0x40ad94 into jump table
// 0x40ad44. Event 0x15 (a panel item click) maps item id - 0x3144 through byte
// table 0x40ae18 into jump table 0x40adec. Every other event or item falls to
// 0x40ad2d (return 0).
//
// Each route keeps the address of its case block, so a test can decode the
// executable's tables and compare them with the port instead of trusting a
// re-typed switch.
// ============================================================================

#include <array>
#include <cstdint>
#include <optional>

namespace poolup::game::app {

// What 0x40a4a0 does with an event.
enum class EventAction : std::uint8_t {
    toggle_menu_panel,   // 0x12: panel 0x311d on the active screen
    menu_item,           // 0x15: dispatch the item id
    dismiss_overlay,     // 0x1a: hide catcher 0x3118 and panel 0x311d
    open_game,           // 0x59: 0x42e610(0) then screen 0x2000
    open_hall_of_fame,   // 0x4e, 0x5d: screen 0x2006
    open_wedstrijd,      // 0x5e: screen 0x2008
    open_controls,       // 0x5f: screen 0x2009
    open_about,          // 0x60: screen 0x2001
    open_screen_200a,    // 0x61: screen 0x200a
    music_stop,          // 0x50: release the music object
    music_play,          // 0x58: play 6001 on the intro, else 6000 + index
    cursor_hide,         // 0x56: hide counter +0x60
    cursor_show,         // 0x57: show counter +0x60
    high_scores_clear,   // 0x5b: rank list +0x1f0 count = 0
    high_score_push,     // 0x62: insert a rank into +0x1f0
    high_score_rank,     // 0x63: store the pending rank at +0x204
    sound_reset,         // 0x64
    store_68,            // 0x65: app +0x68 = argument
    store_6c,            // 0x66: app +0x6c = argument
};

struct EventRoute {
    std::uint32_t event;
    EventAction action;
    std::uint32_t case_va;  // jump table target of 0x40ad44
};

// Only the routed events; 0x40a4a0 ignores every other event in 0x12..0x66.
inline constexpr std::array<EventRoute, 20> kEventRoutes{{
    {0x12, EventAction::toggle_menu_panel, 0x40a865},
    {0x15, EventAction::menu_item, 0x40a5ec},
    {0x1a, EventAction::dismiss_overlay, 0x40ac05},
    {0x4e, EventAction::open_hall_of_fame, 0x40a512},
    {0x50, EventAction::music_stop, 0x40aa8d},
    {0x56, EventAction::cursor_hide, 0x40abcf},
    {0x57, EventAction::cursor_show, 0x40ab9a},
    {0x58, EventAction::music_play, 0x40aa2a},
    {0x59, EventAction::open_game, 0x40a4dc},
    {0x5b, EventAction::high_scores_clear, 0x40a98d},
    {0x5d, EventAction::open_hall_of_fame, 0x40a512},
    {0x5e, EventAction::open_wedstrijd, 0x40a53d},
    {0x5f, EventAction::open_controls, 0x40a569},
    {0x60, EventAction::open_about, 0x40a595},
    {0x61, EventAction::open_screen_200a, 0x40a5c0},
    {0x62, EventAction::high_score_push, 0x40a9ad},
    {0x63, EventAction::high_score_rank, 0x40aa0a},
    {0x64, EventAction::sound_reset, 0x40ab14},
    {0x65, EventAction::store_68, 0x40ab60},
    {0x66, EventAction::store_6c, 0x40ab7d},
}};

// What the 0x15 case does with a panel item id.
enum class ItemAction : std::uint8_t {
    open_screen_200a,   // 0x3144: event 0x61 unless screen tag is 0x7550
    open_game_new,      // 0x314c: +0xe4 = 1 then screen 0x2000
    open_hall_of_fame,  // 0x314e: event 0x5d unless tag 0x7350
    open_wedstrijd,     // 0x314f: event 0x5e unless tag 0x696e
    open_controls,      // 0x3150: event 0x5f unless tag 0x6350
    one_player,         // 0x3151: +0xe4 = 1 then screen 0x2000
    two_players,        // 0x3152: +0xe4 = 0 then screen 0x2000
    toggle_settings,    // 0x3153 effects, 0x3154 music
    open_about,         // 0x3155: event 0x60 unless tag 0x6372
    quit,               // 0x3156: application vtable +0x9c
};

struct ItemRoute {
    std::uint16_t id;
    ItemAction action;
    std::uint32_t case_va;  // jump table target of 0x40adec
};

// Only the routed items; ids 0x3145..0x314b and 0x314d fall to 0x40ad2d.
inline constexpr std::array<ItemRoute, 11> kItemRoutes{{
    {0x3144, ItemAction::open_screen_200a, 0x40a60e},
    {0x314c, ItemAction::open_game_new, 0x40a6fe},
    {0x314e, ItemAction::open_hall_of_fame, 0x40a649},
    {0x314f, ItemAction::open_wedstrijd, 0x40a684},
    {0x3150, ItemAction::open_controls, 0x40a6bf},
    {0x3151, ItemAction::one_player, 0x40a6fa},
    {0x3152, ItemAction::two_players, 0x40a729},
    {0x3153, ItemAction::toggle_settings, 0x40a759},
    {0x3154, ItemAction::toggle_settings, 0x40a759},
    {0x3155, ItemAction::open_about, 0x40a806},
    {0x3156, ItemAction::quit, 0x40a841},
}};

[[nodiscard]] constexpr std::optional<EventAction> event_action(
    std::uint32_t event) noexcept {
    for (const EventRoute& route : kEventRoutes) {
        if (route.event == event) return route.action;
    }
    return std::nullopt;
}

[[nodiscard]] constexpr std::optional<ItemAction> item_action(
    std::uint16_t id) noexcept {
    for (const ItemRoute& route : kItemRoutes) {
        if (route.id == id) return route.action;
    }
    return std::nullopt;
}

} // namespace poolup::game::app

#endif // POOLUP_GAME_APP_EVENTS_H
