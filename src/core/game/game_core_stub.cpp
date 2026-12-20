#include "game_core_stub.h"

#include <poolup/game/table_layout.h>
#include <poolup/resources/pe_resources.h>

#include <poolup/game/physics.h>
#include <poolup/game/rules.h>
#include <poolup/resources/audio_decoder.h>
#include <poolup/resources/image_decoder.h>
#include <poolup/resources/msf_reader.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace poolup::game {
namespace {

// FUN_004100a0: joker/explosion sprite sheet, 7 frames of 55 x 56 stacked
// bottom-up (392 / 7). `this_01[0x27] = 0x7d` sets a 125 ms figure whose
// exact role (per-frame vs. total) is not traced; the port treats it as the
// per-frame duration, for a 7 x 125 ms = 875 ms playback.
constexpr std::uint16_t kJokerExplosionBitmap = 3400;
constexpr int kJokerExplosionFrames = 7;
constexpr float kJokerExplosionFrameMs = 125.0f;  // 0x7d, see above

// FUN_00410630: `(3 < pocket) + 0xed8` — bitmap 3800 (0xed8) for pockets
// 1..3, 3801 (0xed9) for pockets 4..6.
constexpr std::uint16_t kCalledPocketMarkerBitmap = 3800;

// DAT_004528fc / DAT_00452914, read directly from Pool 'm Up.exe (file
// offset = VA - 0x400000): the widget's own (x, y) per pocket number
// (array index == pocket number, 1..6; index 0 is unused). These are the
// marker's top-left relative to the table widget (its parent, add kTableX/Y), and
// are NOT the pocket bitmap's bounding-box center: the corner pockets'
// true mouth sits noticeably off-center in their 22x22 art (shifted
// towards the table), which is why centering the 20x20 marker on
// table_pieces_[...] (the previous approach) placed it visibly outside
// the hole. Index 0 matches pocket 1 (top-left) here since param_1 is
// 1-based in FUN_00410630.
inline constexpr std::array<std::pair<int, int>, 6> kCalledPocketMarkerPosition{{
    {16, 17},    // pocket 1: top-left corner
    {262, 9},    // pocket 2: top-middle
    {508, 17},   // pocket 3: top-right corner
    {507, 263},  // pocket 4: bottom-right corner
    {262, 272},  // pocket 5: bottom-middle
    {17, 263},   // pocket 6: bottom-left corner
}};

// FUN_00401910 mode 1 color key (ball sprite bonus texture); reused here
// because "aim-8-ch" has no RAX mask in the MSF, the same mode-1 shape.
constexpr std::uint8_t kColorKeyIndex = 0xfd;

// Decodes a RIW image of MSF for a Bitmap RGBA.
bool decode_bitmap_entry(std::span<const std::byte> msf,
                         const resources::msf::MsfsArchive& archive,
                         std::size_t entry_index,
                         std::span<const std::uint8_t> palette,
                         GameCoreStub::Bitmap& out) {
    std::vector<std::byte> data;
    if (resources::msf::extract_entry(msf, archive, entry_index, data) !=
        resources::msf::MsfsError::ok) {
        return false;
    }

    resources::decode::DecodedImage image;
    if (resources::decode::decode_riw(data, palette, image) !=
        resources::decode::ImageError::ok) {
        return false;
    }

    out.width = image.width;
    out.height = image.height;
    out.bottom_up = image.bottom_up;
    out.rgba = std::move(image.pixels);
    // RIW header 14/15: flag 1 + key palette index (observed on 831/832/841/
    // 842; the original loader's use of it is UNVERIFIED beyond the intro).
    out.has_key = false;
    if (data.size() > 15 && static_cast<std::uint8_t>(data[14]) == 1 &&
        palette.size() >= (static_cast<std::size_t>(static_cast<std::uint8_t>(data[15])) + 1) * 3) {
        const std::size_t k = static_cast<std::uint8_t>(data[15]) * 3u;
        out.has_key = true;
        out.key_rgb = {palette[k], palette[k + 1], palette[k + 2]};
    }
    return true;
}

bool decode_bitmap(std::span<const std::byte> msf,
                   const resources::msf::MsfsArchive& archive,
                   std::string_view name,
                   std::span<const std::uint8_t> palette,
                   GameCoreStub::Bitmap& out) {
    const auto index = resources::msf::find_entry_by_name(archive, name);
    if (!index) return false;
    return decode_bitmap_entry(msf, archive, *index, palette, out);
}

// By id, for entries that share a name (7001..7003 are all `wedinstr`).
bool decode_bitmap_id(std::span<const std::byte> msf,
                      const resources::msf::MsfsArchive& archive,
                      std::uint16_t id, std::span<const std::uint8_t> palette,
                      GameCoreStub::Bitmap& out) {
    const auto index = resources::msf::find_entry_by_id(archive, id);
    if (!index) return false;
    return decode_bitmap_entry(msf, archive, *index, palette, out);
}

} // namespace

// Screen object of the port while the original classes are not ported. The
// manager owns it exactly as 0x42af50 owns an original screen; `content_`
// selects the prototype drawing/input code.
class GameCoreStub::StubScreen final : public screens::ScreenObject {
public:
    StubScreen(Screen content, bool visible)
        : ScreenObject(GameCoreStub::screen_id(content)),
          content_(content),
          visible_(visible) {}

    [[nodiscard]] Screen content() const noexcept { return content_; }

    // 0x40b5a0 reads the widget's own visible flag and its owner chain. A
    // stub screen has no widget parent, so only its own flag is modelled.
    [[nodiscard]] bool invalidation_needed() const noexcept override {
        return visible_;
    }
    void prepare_to_leave() override {}                 // vtable +0xb0
    void set_visible(bool visible, int) override {      // vtable +0x7c
        visible_ = visible;
    }
    void invalidate() override {}                      // vtable +0x20
    void paint() override {}                           // vtable +0x50
    void cleanup_before_destroy() override {}           // vtable +0xa8
    void destroy_slot() override {}                    // vtable +0xac
    void release_components() override {}               // 0x419280
    // vtable +0xa0. The game screen's is 0x407ad0 (creates its widgets);
    // the prototype already builds them in start_table(), so this is empty
    // until that construction is moved into the screen class.
    void first_activation() override {}

private:
    Screen content_;
    bool visible_ = false;
};

// AppHost of the ported 0x40a4a0 dispatcher.
class GameCoreStub::AppHostAdapter final : public app::AppHost {
public:
    explicit AppHostAdapter(GameCoreStub& owner) : owner_(owner) {}

    void open_screen(std::uint32_t screen_id) override {
        owner_.request_screen(screen_id);  // 0x42af50
    }
    [[nodiscard]] std::uint32_t active_screen_id() const override {
        return GameCoreStub::screen_id(owner_.screen());
    }
    [[nodiscard]] std::uint32_t active_screen_tag() const override {
        return owner_.active_screen_tag();
    }
    void play_music(std::uint32_t rwav_id) override {
        owner_.play_app_music(rwav_id);  // 0x418940 + 0x418ef0(1) + 0x418e60
    }
    void restart_music() override { owner_.restart_app_music(); }
    void release_music() override { owner_.stop_app_music(); }
    void stop_all_sound() override {  // 0x419000
        for (int channel = 0; channel < sound::kChannelCount; ++channel) {
            owner_.stop_channel(channel);
        }
    }
    void apply_game_sound_settings() override {  // 0x409330
        owner_.apply_sound_settings();
    }
    void reset_sound() override {  // 0x418fd0 / 0x418f20(4, 0)
        owner_.channels_.reset_priorities();
        owner_.apply_sound_settings();
    }
    void show_cursor(bool show) override {
        // 0x451450/0x451454: the host cursor interface has no hidden state;
        // recorded as UNVERIFIED in docs/HANDOFF.md.
        (void)show;
    }
    void set_cursor(std::uint32_t cursor_id) override {  // 0x42df80
        owner_.apply_cursor(static_cast<std::uint16_t>(cursor_id));
    }
    void quit() override {  // application vtable +0x9c
        owner_.state_.running = false;
    }

private:
    void log(const char* text) const {
        if (owner_.host_ && owner_.host_->logger) {
            owner_.host_->logger->log(text);
        }
    }
    GameCoreStub& owner_;
};

// Screen ids of the original. `menu` is screen 0x200a, the plain furniture
// screen (tag 0x806; its +0xa0 is 0x410c20).
std::uint32_t GameCoreStub::screen_id(Screen content) noexcept {
    switch (content) {
    case Screen::intro:
        return 0x2007;
    case Screen::table:
        return 0x2000;
    case Screen::controls:
        return 0x2009;
    case Screen::hall_of_fame:
        return 0x2006;
    case Screen::about:
        return 0x2001;
    case Screen::wedstrijd:
        return wedstrijd::kScreenId;
    case Screen::menu:
    default:
        return 0x200a;
    }
}

GameCoreStub::Screen GameCoreStub::screen_content(std::uint32_t id) noexcept {
    switch (id) {
    case 0x2007:
        return Screen::intro;
    case 0x2000:
        return Screen::table;
    case 0x2009:
        return Screen::controls;
    case 0x2006:
        return Screen::hall_of_fame;
    case 0x2001:
        return Screen::about;
    case 0x2008:
        return Screen::wedstrijd;
    case 0x200a:
        return Screen::menu;
    default:
        return Screen::menu;
    }
}

GameCoreStub::Screen GameCoreStub::screen() const noexcept {
    if (!screens_) return Screen::menu;
    const screens::ScreenObject* active = screens_->active_screen();
    if (active == nullptr) return Screen::menu;
    return static_cast<const StubScreen*>(active)->content();
}

// 0x42af50 for a screen id: resolves the class key of the target catalog and
// lets the manager create or reuse the screen.
void GameCoreStub::show_screen(Screen content) {
    if (!screens_) {
        screens_ = std::make_unique<screens::ScreenManager>(
            [this](std::uint32_t cursor) { apply_cursor(cursor); });
    }
    const std::uint32_t id = screen_id(content);
    const screens::ScreenClass* target = screens::screen_class_for_id(id);
    const std::uint32_t class_key = target != nullptr ? target->tag : 0;
    (void)screens_->open(
        class_key, id, false,
        [](std::uint32_t, screens::ScreenId requested, screens::ScreenManager&,
           std::uint32_t) -> std::unique_ptr<screens::ScreenObject> {
            return std::make_unique<StubScreen>(screen_content(requested),
                                               false);
        });

    apply_wedstrijd_widgets();

    // Music of the screen (0x40aa2a: the intro plays 6001 introloo, the other
    // menu screens 6000 + index). The game screen plays its own track on the
    // music channel, so the app music object is released when it opens. The
    // exact arbitration between the two music objects is UNVERIFIED.
    if (content == Screen::table) {
        stop_app_music();
        app_events_.release_music_object();
    } else {
        AppHostAdapter host(*this);
        (void)app_events_.dispatch(0x58, id, 0, host);
    }
}

// 0x42af50 target for an app screen request. The manager reuses an existing
// screen object; the port keeps its match when the game screen is requested
// again because the screen class callbacks are not ported yet.
void GameCoreStub::request_screen(std::uint32_t id) {
    switch (id) {
    case 0x2000:  // game
        if (screen() != Screen::table) start_new_game();
        break;
    case 0x2006:  // Hall of Fame
        enter_hall_of_fame();
        break;
    case 0x2001:  // About
        show_screen(Screen::about);
        break;
    case 0x2009:  // Controls
        show_screen(Screen::controls);
        break;
    case 0x200a:  // plain furniture screen
        show_screen(Screen::menu);
        break;
    case 0x2008:  // Wedstrijd (0x4142e0)
        show_screen(Screen::wedstrijd);
        break;
    default:
        break;
    }
}

// Widget class tag of the active screen (+0x40), checked by 0x40a4a0 before
// some requests. The game screen is compared by id at +0x44 instead.
std::uint32_t GameCoreStub::active_screen_tag() const noexcept {
    switch (screen()) {
    case Screen::menu:
        return 0x7550;  // 0x200a
    case Screen::hall_of_fame:
        return 0x7350;  // 0x2006
    case Screen::controls:
        return 0x6350;  // 0x2009
    case Screen::about:
        return 0x6372;  // 0x2001
    case Screen::intro:
        return 0x6950;  // 0x2007, pushed at 0x414808
    case Screen::wedstrijd:
        return wedstrijd::kClassTag;  // 0x696e, constructor 0x414260
    case Screen::table:
    default:
        return 0;  // 0x2000: id check, no tag check
    }
}

GameCoreStub::GameCoreStub() {
    state_.running = false;
}

InitResult GameCoreStub::init(const platform::HostInterfaces& host) {
    InitResult result;
    host_ = &host;

    if (!host.framebuffer || !host.input || !host.logger) {
        result.success = false;
        result.error_message = "Missing mandatory platform interfaces";
        return result;
    }

    host_->logger->log(" Pool 'm Up port - initializing core (stub)");

    // Physics events feed the rules (the original chain:
    // sim → 0x419390 → table handler 0x403f50).
    sim_.set_event_handler([this](physics::EventType type, int argument) {
        switch (type) {
        case physics::EventType::BallCollision:
            // 0x35: first contact rule (0x405190); the table returns 0, so
            // the game screen plays its effect (0x40875b).
            match_.on_collision(argument);
            play_effect(0x35, argument);
            break;
        case physics::EventType::Pocket:
            // 0x37: hood rule (0x404ac0) → 0x38/0x39. events
            (void)match_.on_pocket(argument);
            break;
        case physics::EventType::CushionHit:
            // 0x36: the game screen plays nothing (0x4085cd).
            break;
        case physics::EventType::PocketResolved: {
            // 0x48: the game screen always plays the explosion animation
            // (FUN_004100a0), respotted or not; a negative argument also
            // hides the ball's widgets (see Ball::exploded).
            const int number = argument < 0 ? -argument : argument;
            if (const physics::Ball* ball = sim_.ball_by_number(number)) {
                trigger_explosion(ball->position.x, ball->position.y);
            }
            play_effect(static_cast<int>(type), argument);
            break;
        }
        case physics::EventType::RandomImpulse:
        case physics::EventType::Magnetic:
            // 0x47 and 0x49 pass the table (0x404185) to the game screen.
            play_effect(static_cast<int>(type), argument);
            break;
        default:
            break;
        }
    });

    install_match_handlers();

    state_.running = true;
    state_.game_over = false;
    state_.bonus_round = false;
    // 0x409e80: the application starts with the one-player flag +0xe4 = 1.
    app_events_.set_one_player(true);
    state_.players = 1;
    state_.current_player = 0;
    state_.scores[0] = 0;
    state_.scores[1] = 0;
    state_.turn_count = 0;
    state_.frame = 0;
    show_screen(Screen::menu);

    load_assets();
    load_settings();
    load_high_scores();
    load_cursors();
    apply_cursor(kCursorDefault);  // 0x40abb1: ShowCursor(1), cursor 0

    // 0x410c20: the Menu tab 0x311c is always visible; the catcher 0x3118
    // and the panel 0x311d start hidden. The root only gathers the recovered
    // furniture in layer order for painting and hit testing.
    menu_root_ = std::make_unique<Widget>(WidgetClass::panel, 0,
                                          WidgetRect{0, 0, 640, 480}, 0);
    // The root plays the app's event sink: widget mouse handlers send their
    // events up the parent chain to 0x40a4a0's cases (0x12/0x1a/0x15).
    menu_root_->set_event_handler(
        [this](std::uint32_t event, std::uint32_t arg1, std::uint32_t) {
            return handle_app_event(event, arg1);
        });
    // Requests bubbled up by the screens (0x419430): kind 5 is the high-score
    // table object, kind 8 the pending Hall-of-Fame rank. Kind 0xc (reset) is
    // not ported.
    menu_root_->set_request_handler(
        [this](std::uint32_t kind, std::uint32_t, std::uintptr_t& out) {
            switch (kind) {
            case 5:
                out = reinterpret_cast<std::uintptr_t>(&high_scores_);
                return true;
            case 8:
                out = static_cast<std::uintptr_t>(
                    static_cast<std::uint32_t>(hof_pending_rank_));
                return true;
            default:
                return false;
            }
        });
    menu_root_->add_child(menu::create_catcher());
    auto panel = std::make_unique<menu::MenuPanel>();
    menu_panel_ = panel.get();
    menu_root_->add_child(std::move(panel));
    menu_root_->add_child(menu::create_menu_tab());
    // Wedstrijd 0x4142e0: title, pages and buttons; shown only on that screen.
    {
        using namespace wedstrijd;
        const auto size_of = [this](std::uint16_t id, int& w, int& h) {
            const auto found = wedstrijd_bitmaps_.find(id);
            w = found != wedstrijd_bitmaps_.end() ? found->second.width : 0;
            h = found != wedstrijd_bitmaps_.end() ? found->second.height : 0;
        };
        int w = 0, h = 0;
        size_of(kTitleBitmap, w, h);
        menu_root_->add_child(std::make_unique<BitmapWidget>(
            kTitleId, kTitleBitmap, WidgetRect{kTitleX, kTitleY, kTitleX + w, kTitleY + h},
            kTitleLayer));
        for (std::size_t i = 0; i < kPageIds.size(); ++i) {
            size_of(kPageBitmaps[i], w, h);
            menu_root_->add_child(std::make_unique<BitmapWidget>(
                kPageIds[i], kPageBitmaps[i],
                WidgetRect{kPageX, kPageY, kPageX + w, kPageY + h}, kPageLayers[i]));
        }
        for (const ButtonSpec& button : kButtons) {
            size_of(button.up, w, h);
            menu_root_->add_child(std::make_unique<ButtonWidget>(
                button.id, ButtonBitmaps{button.up, button.pressed, button.highlight, 0},
                WidgetRect{button.x, button.y, button.x + w, button.y + h}, button.layer));
        }
        apply_wedstrijd_widgets();
    }
    refresh_menu_panel();

    // Confirmed against the original executable: launch goes straight into
    // a 1-player table (one-player flag above, +0xe4), not a
    // standalone menu screen. The Menu tab/panel stay reachable over the
    // table (see draw_menu_overlay/handle_input) for New Game, 2 Players,
    // Hall of Fame, Quit, etc.
    start_new_game();

    result.success = true;
    return result;
}

void GameCoreStub::install_match_handlers() {
    // Rules interface events: sounds and indicators.
    match_.set_ui_handler([this](int id, int argument) {
        // Game screen handler 0x408530: panel, messages and pocketed balls.
        // 0x4099d0 shows the ball icon only when the simulator slot of that
        // ball exists (sim + 0x14 + n · 4).
        const int ball = argument < 0 ? -argument : argument;
        const bool ball_exists =
            ball <= 15 && sim_.ball_by_number(ball) != nullptr;
        panel_.on_event(match_, id, argument, ball_exists,
                        static_cast<std::uint32_t>(now_ms_));
        play_effect(id, argument);
        if (id == static_cast<int>(rules::UiEvent::DiamondGameOver)) {
            on_diamond_game_over();
        }
        if (id == 0x41) {  // end of game
            state_.game_over = true;
            // 0x408981..0x4089f5: one-shot timer, event 0x4f after 0xbc2 ms.
            bonus_music_at_ = static_cast<std::uint32_t>(now_ms_) +
                              sound::kBonusMusicDelayMs;
        }
        (void)argument;
    });

    // Calls of the table on the current player's cue widget. The port keeps
    // one cue widget; the original has one per player (0x403d9d, 0x403e00),
    // and only the current player's widget receives these calls.
    match_.set_cue_handler([this](int /*player*/, rules::CueCommand command,
                                  int placement) {
        if (command == rules::CueCommand::BallInHand) {
            cue_control_.begin_ball_in_hand(placement);  // 0x40b980
        } else {
            // 0x40b9a0: state 5 and update(force = 1).
            (void)cue_control_.begin_aim(sim_.ball_at(0), last_mouse_x_,
                                         last_mouse_y_,
                                         static_cast<std::uint32_t>(now_ms_));
        }
    });
}

// --- Settings persisted via Storage -----------------------------------

// poolemup.ini [Settings] (0x409e80 reads, 0x40a2a0 writes).
constexpr std::string_view kSettingsStorageKey = "poolemup.ini/Settings";

void GameCoreStub::save_settings() {
    if (!host_ || !host_->storage) return;
    // 0x40a2a0 writes SoundTrack and SoundEffects. The one-player flag +0xe4
    // is not saved, and "Lost" (+0xf4) and [Paths] UploadPath are not
    // modelled yet.
    ini::Section settings;
    settings["SoundTrack"] = app_events_.music_enabled() ? "1" : "0";
    settings["SoundEffects"] = app_events_.effects_enabled() ? "1" : "0";
    const std::string text = ini::format(settings);
    host_->storage->write(
        kSettingsStorageKey,
        std::span<const std::uint8_t>(
            reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

void GameCoreStub::load_settings() {
    if (!host_ || !host_->storage) return;
    const auto raw = host_->storage->read(kSettingsStorageKey);
    if (!raw.empty()) {
        const std::string text(raw.begin(), raw.end());
        const ini::Section settings = ini::parse(text);
        // 0x409e80: a missing key keeps the default 1.
        app_events_.set_music_enabled(
            ini::value(settings, "SoundTrack", 1) != 0);
        app_events_.set_effects_enabled(
            ini::value(settings, "SoundEffects", 1) != 0);
    } else {
        // Port-only migration: the old 2-byte blob under "settings".
        // Older blobs have a third byte with the player count. It is
        // ignored: 0x409e80 always starts with one player (+0xe4 = 1).
        const auto blob = host_->storage->read("settings");
        if (blob.size() != 2 && blob.size() != 3) return;
        app_events_.set_music_enabled(blob[0] != 0);
        app_events_.set_effects_enabled(blob[1] != 0);
    }
    apply_sound_settings();
}

// The hi-score object is created with the main window (0x409e80 ->
// 0x411940) and destroyed at exit (0x411ae0), which saves the ini
// (0x411fc0). The port keeps the section text in Storage under the key that
// mirrors poolemup.ini.
void GameCoreStub::load_high_scores() {
    if (!host_ || !host_->storage) return;
    const auto raw = host_->storage->read(highscore::kIniStorageKey);
    if (raw.empty()) return;
    const std::string text(raw.begin(), raw.end());
    high_scores_.load_ini(ini::parse(text));
}

void GameCoreStub::save_high_scores() {
    if (!host_ || !host_->storage) return;
    const std::string text = ini::format(high_scores_.save_ini());
    host_->storage->write(
        highscore::kIniStorageKey,
        std::span<const std::uint8_t>(
            reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

void GameCoreStub::load_assets() {
    if (!host_ || !host_->storage || !host_->logger) return;

    const auto raw = host_->storage->read("game/PoolEmUp.MSF");
    if (raw.empty()) {
        host_->logger->warn("MSF not found; using placeholder");
        return;
    }

    const std::span<const std::byte> msf(
        reinterpret_cast<const std::byte*>(raw.data()), raw.size());

    resources::msf::MsfsArchive archive;
    if (resources::msf::inspect_msf(msf, archive) !=
        resources::msf::MsfsError::ok) {
        host_->logger->error(" Invalid MSF; using placeholder");
        return;
    }

    // RCX (256 colors) palette used by 8 bpp images.
    resources::decode::RcxPalette palette;
    const auto palette_index =
        resources::msf::find_entry_by_name(archive, "poolemup");
    if (palette_index) {
        std::vector<std::byte> palette_data;
        if (resources::msf::extract_entry(msf, archive, *palette_index,
                                          palette_data) ==
                resources::msf::MsfsError::ok &&
            resources::decode::decode_rcx(palette_data, palette) ==
                resources::decode::ImageError::ok) {
            host_->logger->log("RCX palette loaded (256 colors)");
        }
    }

    palette_rgb_ = palette.rgb;
    palette_inverse_ = palette.table_256x256;
    palette_weights_ = palette.table_128x256;
    palette_index_of_rgb_.clear();
    for (std::size_t i = 0; i * 3 + 2 < palette_rgb_.size(); ++i) {
        const std::uint32_t key = (std::uint32_t{palette_rgb_[i * 3]} << 16) |
                                  (std::uint32_t{palette_rgb_[i * 3 + 1]} << 8) |
                                  palette_rgb_[i * 3 + 2];
        palette_index_of_rgb_.emplace(key, static_cast<std::uint8_t>(i));
    }
    load_ball_sprites(archive, msf);
    load_table_pieces(archive, msf);
    load_cue_sprites(archive, msf);
    load_panel_bitmaps(archive, msf);
    load_explosion_assets(archive, msf);

    // Game table.
    if (decode_bitmap(msf, archive, "poolgame", palette.rgb, table_)) {
        host_->logger->log(" Loaded actual backsolo: " +
                           std::to_string(table_.width) + "x" +
                           std::to_string(table_.height));
    }

    // Menu screen: background 5100 and the Menu tab/panel art 5000..5004
    // (0x410c20, 0x413460).
    decode_bitmap(msf, archive, "menu8grn", palette.rgb, menu_background_);
    decode_bitmap(msf, archive, "menu", palette.rgb, menu_tab_);
    decode_bitmap(msf, archive, "menuoffu", palette.rgb, menu_off_up_);
    decode_bitmap(msf, archive, "menuoffh", palette.rgb, menu_off_hi_);
    decode_bitmap(msf, archive, "menuonup", palette.rgb, menu_on_up_);
    decode_bitmap(msf, archive, "menuonhi", palette.rgb, menu_on_hi_);
    // About screen 0x2001 (0x40d110): bitmap 1800 "aboutpoo".
    decode_bitmap(msf, archive, "aboutpoo", palette.rgb, menu_about_texture_);
    // Controls screen 0x2009 (0x410880): bitmap 5105 "controls".
    decode_bitmap(msf, archive, "controls", palette.rgb, controls_);
    // Wedstrijd screen 0x2008 (0x4142e0): title 7000, instruction pages
    // 7001..7003 and the two arrow buttons (7005..7007, 7010..7012).
    {
        std::vector<std::uint16_t> ids{wedstrijd::kTitleBitmap};
        ids.insert(ids.end(), wedstrijd::kPageBitmaps.begin(), wedstrijd::kPageBitmaps.end());
        for (const wedstrijd::ButtonSpec& button : wedstrijd::kButtons) {
            ids.insert(ids.end(), {button.up, button.pressed, button.highlight});
        }
        for (const std::uint16_t id : ids) {
            Bitmap bitmap;
            if (decode_bitmap_id(msf, archive, id, palette.rgb, bitmap)) {
                wedstrijd_bitmaps_[id] = std::move(bitmap);
            }
        }
    }
    // Intro screen 0x2007: 801/802/804 and the logo pairs 831/832, 841/842.
    decode_bitmap(msf, archive, "intro1", palette.rgb, intro1_);
    decode_bitmap(msf, archive, "intro2", palette.rgb, intro2_);
    decode_bitmap(msf, archive, "intro5", palette.rgb, intro5_);
    decode_bitmap(msf, archive, "intro31", palette.rgb, intro31_);
    decode_bitmap(msf, archive, "intro32", palette.rgb, intro32_);
    decode_bitmap(msf, archive, "intro41", palette.rgb, intro41_);
    decode_bitmap(msf, archive, "intro42", palette.rgb, intro42_);

    // Hall of Fame screen 0x2006 (0x417580): bitmap 5110 at (0x86, 0x11) over
    // 5100; the entries are drawn with the font 5710 and its 5711 widths.
    decode_bitmap(msf, archive, "hof8grnd", palette.rgb, hof_);
    const auto font_text = [&](std::uint16_t id, std::vector<std::uint8_t>& out) {
        const auto index = resources::msf::find_entry_by_id(archive, id);
        if (!index) return;
        std::vector<std::byte> data;
        if (resources::msf::extract_entry(msf, archive, *index, data) !=
            resources::msf::MsfsError::ok) {
            return;
        }
        out.resize(data.size());
        for (std::size_t i = 0; i < data.size(); ++i) {
            out[i] = static_cast<std::uint8_t>(data[i]);
        }
    };
    std::vector<std::uint8_t> font_data;
    font_text(font::kLettersId, font_atlas_);
    font_text(font::kFontDataId, font_data);
    font_text(font::kLettersSmallId, font_small_atlas_);
    // The RIW pixel rows start after the 18-byte header.
    if (font_atlas_.size() > 18) {
        font_atlas_.erase(font_atlas_.begin(), font_atlas_.begin() + 18);
    } else {
        font_atlas_.clear();
    }
    if (font_small_atlas_.size() > 18) {
        font_small_atlas_.erase(font_small_atlas_.begin(),
                                font_small_atlas_.begin() + 18);
    } else {
        font_small_atlas_.clear();
    }
    font_metrics_ = font::Metrics::parse(font_data);

    // Game screen sound objects (0x407edd..0x4082e9): RWAV 6002..6019, then
    // 6000 mainloop and 6001 introloo.
    for (int i = 0; i < sound::kSoundCount; ++i) {
        load_sound_by_id(archive, msf, sound::rwav_id(i),
                         sounds_[static_cast<std::size_t>(i)]);
    }
    host_->logger->log("RWAV sounds loaded");

    // Music on channel 0 (0x408332 in the game screen constructor). The
    // menu screens are not ported; the app plays 6000 for them as well
    // (0x40aa7a with +0x5c = 0) except screen 0x2007 (introloo).
    apply_sound_settings();
}

void GameCoreStub::load_ball_sprites(const resources::msf::MsfsArchive& archive,
                                     std::span<const std::byte> msf) {
    const auto block = [&](std::uint16_t id) {
        std::vector<std::byte> data;
        const auto index = resources::msf::find_entry_by_id(archive, id);
        if (index) {
            (void)resources::msf::extract_entry(msf, archive, *index, data);
        }
        return data;
    };
    // FUN_00401b10: shared tables.
    ball_tables_loaded_ =
        parse_ball_sprite_tables(block(kTransformTableId),
                                 block(kPixelBaseTableId),
                                 block(kAlphaRowBeginId), block(kAlphaRowEndId),
                                 block(kIndexRowBeginId), block(kIndexRowEndId),
                                 block(kAlphaMaskId), ball_tables_) ==
        BallSpriteError::ok;
    // FUN_00401a10: one texture per ball, plus the bonus texture.
    for (std::size_t slot = 0; slot < ball_textures_.size(); ++slot) {
        const std::uint16_t id =
            slot == 16 ? kBonusTextureId
                       : ball_texture_id(static_cast<int>(slot), 0);
        const auto data = block(id);
        auto& texture = ball_textures_[slot];
        texture.clear();
        if (data.size() == kBallTextureBytes) {
            texture.resize(data.size());
            std::memcpy(texture.data(), data.data(), data.size());
        } else {
            ball_tables_loaded_ = false;
        }
    }
    if (host_ && host_->logger) {
        host_->logger->log(ball_tables_loaded_
                               ? "Ball sprite tables loaded (3000..3260)"
                               : "Ball sprite tables missing or invalid");
    }
}

bool GameCoreStub::load_masked_bitmap(const resources::msf::MsfsArchive& archive,
                                      std::span<const std::byte> msf,
                                      std::uint16_t id, MaskedBitmap& piece) {
    const auto block = [&](std::uint16_t entry) {
        std::vector<std::byte> data;
        const auto index = resources::msf::find_entry_by_id(archive, entry);
        if (index) {
            (void)resources::msf::extract_entry(msf, archive, *index, data);
        }
        return data;
    };
    const auto riw = block(id);
    resources::decode::DecodedImage image;
    if (resources::decode::decode_riw(riw, palette_rgb_, image) !=
        resources::decode::ImageError::ok) {
        return false;
    }
    piece = MaskedBitmap{};
    piece.bitmap.width = image.width;
    piece.bitmap.height = image.height;
    piece.bitmap.bottom_up = image.bottom_up;
    if (image.bpp == 24) {
        // 0x41d670 → 0x4230a0: a 24 bpp RIW is dithered to the 8 bpp
        // palette when loaded.
        const auto indices = resources::decode::dither_bgr24_to_indexed(
            image.pixels, image.width, image.height, palette_rgb_,
            palette_inverse_);
        if (indices.empty()) return false;
        piece.bitmap.rgba.resize(indices.size() * 4);
        for (std::size_t i = 0; i < indices.size(); ++i) {
            const std::uint8_t* rgb = palette_rgb_.data() + indices[i] * 3u;
            piece.bitmap.rgba[i * 4] = rgb[0];
            piece.bitmap.rgba[i * 4 + 1] = rgb[1];
            piece.bitmap.rgba[i * 4 + 2] = rgb[2];
            piece.bitmap.rgba[i * 4 + 3] = 255;
        }
    } else {
        piece.bitmap.rgba = std::move(image.pixels);
    }
    // FUN_0041d670: the RIW header names the RAX mask. RAX = 6-byte
    // header (width, height, 0) then one 6-bit alpha byte per pixel.
    if (const auto mask_id = riw_mask_id(riw)) {
        const auto rax = block(*mask_id);
        const std::size_t count = static_cast<std::size_t>(image.width) *
                                  static_cast<std::size_t>(image.height);
        if (rax.size() >= 6 + count) {
            piece.mask.resize(count);
            for (std::size_t i = 0; i < count; ++i) {
                piece.mask[i] = static_cast<std::uint8_t>(rax[6 + i]);
            }
        }
    }
    return true;
}

void GameCoreStub::load_panel_bitmaps(const resources::msf::MsfsArchive& archive,
                                      std::span<const std::byte> msf) {
    // Bitmaps the game screen panel can show (0x407cf1..0x407e3b,
    // 0x4094b0, 0x4099d0, 0x409bd0).
    panel_bitmaps_.clear();
    std::vector<std::uint16_t> ids{panel::kDigitsBitmap, 0x13ba, 0x13bb, 3500,
                                   3510, 3520, 3501, 3511, 3521,
                                   // Bonus offer dialog (0x40879a).
                                   panel::kOfferDialogBitmap, 0xe1a, 0xe1b,
                                   0xe1c, 0xe24, 0xe25, 0xe26, 0x145a};
    for (std::uint16_t id = 0x1392; id <= 0x13a2; ++id) ids.push_back(id);
    for (std::uint16_t id = 0; id <= 15; ++id) {
        ids.push_back(static_cast<std::uint16_t>(panel::kBallIconBase + id));
    }
    for (const std::uint16_t id : ids) {
        MaskedBitmap piece;
        if (load_masked_bitmap(archive, msf, id, piece)) {
            panel_bitmaps_.emplace(id, std::move(piece));
        }
    }
    if (host_ && host_->logger) {
        host_->logger->log("Panel bitmaps loaded: " +
                           std::to_string(panel_bitmaps_.size()));
    }
}

void GameCoreStub::draw_panel() {
    // Children of the game screen drawn in layer order. Equal layers do not
    // occur among the panel children.
    std::vector<panel::PlacedBitmap> items = panel_.bitmaps();
    std::stable_sort(items.begin(), items.end(),
                     [](const panel::PlacedBitmap& a, const panel::PlacedBitmap& b) {
                         return a.layer < b.layer;
                     });
    const auto digits = panel_bitmaps_.find(panel::kDigitsBitmap);
    std::size_t next_number = 0;
    const auto& numbers = panel_.numbers();
    const auto draw_numbers_below = [&](int layer) {
        while (next_number < numbers.size() &&
               numbers[next_number].layer() < layer) {
            const panel::NumberWidget& number = numbers[next_number++];
            if (digits == panel_bitmaps_.end()) continue;
            const MaskedBitmap& sheet = digits->second;
            const int frame_h = sheet.bitmap.height / panel::kDigitFrames;
            for (int i = 0; i < number.digits(); ++i) {
                const panel::NumberWidget::Digit d = number.digit(i);
                // PROVISIONAL: the bounced digit is clipped to the widget
                // rectangle; the clip passed to 0x417190 is not traced.
                draw_masked_part(sheet, d.value * frame_h, frame_h, d.x,
                                 number.y() + d.y_offset, number.y(),
                                 number.y() + frame_h);
            }
        }
    };
    for (const panel::PlacedBitmap& item : items) {
        draw_numbers_below(item.layer);
        const auto found = panel_bitmaps_.find(item.bitmap);
        if (found == panel_bitmaps_.end()) continue;
        draw_masked_part(found->second, 0, found->second.bitmap.height, item.x,
                         item.y, item.y, item.y + found->second.bitmap.height);
    }
    draw_numbers_below(0x7fffffff);
}

void GameCoreStub::load_cursors() {
    cursors_.clear();
    if (!host_ || !host_->storage) return;
    const auto exe = host_->storage->read("game/Pool 'm Up.exe");
    if (exe.empty()) {
        if (host_->logger) {
            host_->logger->warn(
                "Pool 'm Up.exe not supplied; the original cursors are missing");
        }
        return;
    }
    const std::span<const std::byte> image(
        reinterpret_cast<const std::byte*>(exe.data()), exe.size());
    for (const std::uint16_t id : {kCursorOpenHand, kCursorClosedHand,
                                   kCursorPointingHand, kCursorCrossHair}) {
        resources::pe::CursorImage decoded;
        if (resources::pe::decode_cursor_group(image, id, decoded) !=
            resources::pe::PeError::ok) {
            continue;
        }
        platform::CursorImage cursor;
        cursor.width = decoded.width;
        cursor.height = decoded.height;
        cursor.hot_x = decoded.hot_x;
        cursor.hot_y = decoded.hot_y;
        cursor.rgba = std::move(decoded.rgba);
        cursors_.emplace(id, std::move(cursor));
    }
    if (host_->logger) {
        host_->logger->log("Cursors loaded from the executable: " +
                           std::to_string(cursors_.size()));
    }
}

void GameCoreStub::apply_cursor(std::uint16_t id) {
    // FUN_0042df80: SetCursor only when the id changes.
    if (!cursor_tracker_.select(id) || !host_ || !host_->cursor) return;
    const auto found = cursors_.find(cursor_tracker_.current());
    // A missing resource leaves the host arrow (the executable was not
    // supplied); id 0 is IDC_ARROW in the original.
    host_->cursor->set_cursor(found == cursors_.end() ? nullptr : &found->second);
}

void GameCoreStub::update_cursor() {
    std::uint16_t id = kCursorDefault;
    if (screen() == Screen::table && table_started_) {
        // The cue sets its cursor while hovered (0x40bc23, 0x40bec2) and
        // answers 0x419dd0 for the capture holder (0x40bb90). Elsewhere the
        // widget under the cursor applies its +0x48, 0 for the game screen.
        const CueState state = cue_control_.state();
        const bool owner = cue_control_.hovering() || cue_captured_;
        if (owner && (state == CueState::Aim || state == CueState::Charge)) {
            id = kCursorCrossHair;
        } else if (owner && state == CueState::BallInHand) {
            id = kCursorOpenHand;
        }
    } else if ((screen() == Screen::menu || screen() == Screen::hall_of_fame ||
                screen() == Screen::about || screen() == Screen::controls ||
                screen() == Screen::wedstrijd) &&
               menu_root_ && host_->input) {
        // The widget under the pointer applies its +0x48; the Menu tab is the
        // only recovered menu widget with a cursor (0x6b, set at 0x410d37).
        const Widget* hit =
            menu_root_->hit_test(host_->input->mouse_x(), host_->input->mouse_y());
        if (hit != nullptr && hit->id() == menu::kMenuTabId) {
            id = 0x6b;
        }
    }
    apply_cursor(id);
}

void GameCoreStub::load_table_pieces(const resources::msf::MsfsArchive& archive,
                                     std::span<const std::byte> msf) {
    table_pieces_.clear();
    const auto make = [&](const TablePiece& spec, MaskedBitmap& piece) {
        if (!load_masked_bitmap(archive, msf, spec.bitmap_id, piece)) {
            return false;
        }
        piece.x = kTableX + spec.x;
        piece.y = kTableY + spec.y;
        piece.layer = spec.layer;
        return true;
    };
    const auto add = [&](const TablePiece& spec) {
        MaskedBitmap piece;
        if (make(spec, piece)) table_pieces_.push_back(std::move(piece));
    };
    for (const auto& spec : kTablePockets) add(spec);
    for (const auto& spec : kTableRails) add(spec);
    // FUN_0040f760: per-ball shadow and highlight bitmaps (positions are
    // set per frame by FUN_0040f8e0).
    if (!make({kBallShadowBitmap, 0, 0, 0}, ball_shadow_)) ball_shadow_ = {};
    if (!make({kBallHighlightBitmap, 0, 0, 0}, ball_highlight_)) ball_highlight_ = {};
}

// FUN_004100a0 (3400 "jexplosi", mask 3410) and FUN_00410630 (3800/3801
// "aim-8-ch", no mask). The marker has no RAX mask in the MSF, matching the
// ball sprite's mode-1 bitmaps: it blits with color key 0xfd (the RCX index
// documented at FUN_00401910) instead of an alpha mask.
void GameCoreStub::load_explosion_assets(
    const resources::msf::MsfsArchive& archive,
    std::span<const std::byte> msf) {
    explosion_sprite_ = {};
    if (!load_masked_bitmap(archive, msf, kJokerExplosionBitmap,
                            explosion_sprite_)) {
        explosion_sprite_ = {};
    }
    for (std::size_t i = 0; i < called_pocket_markers_.size(); ++i) {
        MaskedBitmap& marker = called_pocket_markers_[i];
        marker = {};
        const std::uint16_t id = static_cast<std::uint16_t>(
            kCalledPocketMarkerBitmap + i);
        if (!load_masked_bitmap(archive, msf, id, marker)) {
            marker = {};
            continue;
        }
        // Synthesize the mode-1 color key as a mask: 0 hides the key color
        // (0xfd), kAlphaOpaque keeps every other pixel.
        if (marker.mask.empty() && marker.bitmap.valid() &&
            kColorKeyIndex * 3u + 2u < palette_rgb_.size()) {
            const std::uint8_t key_r = palette_rgb_[kColorKeyIndex * 3u];
            const std::uint8_t key_g = palette_rgb_[kColorKeyIndex * 3u + 1u];
            const std::uint8_t key_b = palette_rgb_[kColorKeyIndex * 3u + 2u];
            const std::size_t count =
                static_cast<std::size_t>(marker.bitmap.width) *
                static_cast<std::size_t>(marker.bitmap.height);
            marker.mask.resize(count);
            for (std::size_t p = 0; p < count; ++p) {
                const std::uint8_t* rgb = marker.bitmap.rgba.data() + p * 4;
                const bool keyed =
                    rgb[0] == key_r && rgb[1] == key_g && rgb[2] == key_b;
                marker.mask[p] = keyed ? 0 : kAlphaOpaque;
            }
        }
    }
}

void GameCoreStub::trigger_explosion(float ball_x, float ball_y) {
    if (!explosion_sprite_.bitmap.valid()) return;
    // FUN_00401650-style sprite placement: the ball widget's own top-left,
    // same corner the shadow/highlight offsets are computed from.
    const SpritePosition corner = ball_sprite_position(ball_x, ball_y);
    explosion_x_ = corner.x - 0x15;
    explosion_y_ = corner.y - 0x15;
    explosion_frame_ = 0;
    explosion_timer_ = 0.0f;
    explosion_active_ = true;
}

void GameCoreStub::update_explosion(float delta_seconds) {
    if (!explosion_active_) return;
    const int frame_count = kJokerExplosionFrames;
    const int frame_height = explosion_sprite_.bitmap.height / frame_count;
    if (frame_height <= 0) {
        explosion_active_ = false;
        return;
    }
    explosion_timer_ += delta_seconds * 1000.0f;
    explosion_frame_ = static_cast<int>(explosion_timer_ / kJokerExplosionFrameMs);
    if (explosion_frame_ >= frame_count) {
        explosion_active_ = false;
    }
}

void GameCoreStub::draw_masked_bitmap(const MaskedBitmap& piece) {
    draw_masked_part(piece, 0, piece.bitmap.height, piece.x, piece.y, piece.y,
                     piece.y + piece.bitmap.height);
}

void GameCoreStub::draw_masked_part(const MaskedBitmap& piece, int first_row,
                                    int rows, int x, int y, int clip_top,
                                    int clip_bottom) {
    const Bitmap& bitmap = piece.bitmap;
    if (!bitmap.valid()) return;
    auto* fb = host_->framebuffer.get();
    auto* pixels = fb->pixels();
    if (!pixels) return;
    const int fb_w = fb->width();
    const int fb_h = fb->height();
    const size_t row_bytes = fb->row_bytes();
    const bool masked = !piece.mask.empty();
    const int last_row = std::min(first_row + rows, bitmap.height);

    for (int row = std::max(first_row, 0); row < last_row; ++row) {
        const int dst_y = y + row - first_row;
        if (dst_y < 0 || dst_y >= fb_h) continue;
        if (dst_y < clip_top || dst_y >= clip_bottom) continue;
        const int src_y = bitmap.bottom_up ? (bitmap.height - 1 - row) : row;
        for (int col = 0; col < bitmap.width; ++col) {
            const int dst_x = x + col;
            if (dst_x < 0 || dst_x >= fb_w) continue;
            const size_t src_i =
                static_cast<size_t>(src_y) * static_cast<size_t>(bitmap.width) +
                static_cast<size_t>(col);
            const std::uint8_t* src = bitmap.rgba.data() + src_i * 4;
            std::uint8_t* dst = pixels + static_cast<size_t>(dst_y) * row_bytes +
                                static_cast<size_t>(dst_x) * 4;
            // 0x41f350 case 8: the RAX mask is read top-down (row = visual
            // row) while the bottom-up bitmap is read from row H - 1 - row.
            const size_t mask_i =
                static_cast<size_t>(row) * static_cast<size_t>(bitmap.width) +
                static_cast<size_t>(col);
            const std::uint8_t alpha = masked ? piece.mask[mask_i] : kAlphaOpaque;
            if (alpha == 0) continue;
            if (alpha >= kAlphaOpaque) {
                dst[0] = src[0];
                dst[1] = src[1];
                dst[2] = src[2];
                dst[3] = 255;
                continue;
            }
            // Draw mode 8 (FUN_0041f350): blend in palette space.
            const auto key_of = [](const std::uint8_t* p) {
                return (std::uint32_t{p[0]} << 16) | (std::uint32_t{p[1]} << 8) |
                       p[2];
            };
            const auto s = palette_index_of_rgb_.find(key_of(src));
            const auto d = palette_index_of_rgb_.find(key_of(dst));
            if (s == palette_index_of_rgb_.end() ||
                d == palette_index_of_rgb_.end()) {
                continue;
            }
            const std::uint8_t index = blend_alpha_index(
                palette_inverse_, palette_weights_, s->second, d->second, alpha);
            const std::uint8_t* rgb = palette_rgb_.data() + index * 3u;
            dst[0] = rgb[0];
            dst[1] = rgb[1];
            dst[2] = rgb[2];
            dst[3] = 255;
        }
    }
}

void GameCoreStub::load_cue_sprites(const resources::msf::MsfsArchive& archive,
                                    std::span<const std::byte> msf) {
    cue_sources_loaded_ = false;
    cue_image_valid_ = false;
    cue_image_angle_ = -1.0f;
    const auto raw = [&](std::uint16_t id, std::size_t header) {
        IndexedBitmap b;
        std::vector<std::byte> data;
        const auto index = resources::msf::find_entry_by_id(archive, id);
        if (!index || resources::msf::extract_entry(msf, archive, *index, data) !=
                          resources::msf::MsfsError::ok ||
            data.size() < header) {
            return b;
        }
        b.width = static_cast<int>(static_cast<std::uint8_t>(data[0])) |
                  (static_cast<int>(static_cast<std::uint8_t>(data[1])) << 8);
        const auto h = static_cast<std::int16_t>(
            static_cast<std::uint16_t>(static_cast<std::uint8_t>(data[2])) |
            (static_cast<std::uint16_t>(static_cast<std::uint8_t>(data[3])) << 8));
        b.height = h < 0 ? -h : h;
        const std::size_t n =
            static_cast<std::size_t>(b.width) * static_cast<std::size_t>(b.height);
        if (data.size() < header + n) return IndexedBitmap{};
        b.pixels.resize(n);
        for (std::size_t i = 0; i < n; ++i) {
            b.pixels[i] = static_cast<std::uint8_t>(data[header + i]);
        }
        return b;
    };
    const IndexedBitmap blank = raw(kCueBlankId, 18);
    const int key = find_palette_colour(palette_rgb_, 0, 0, 0);
    if (blank.pixels.empty() || key < 0) return;
    cue_key_ = static_cast<std::uint8_t>(key);
    cue_palette16_ = make_palette16(palette_rgb_);
    cue_diagonal_ = cue_diagonal(blank.width, blank.height);
    for (int q = 0; q < kCueQuadrants; ++q) {
        const IndexedBitmap cue = raw(static_cast<std::uint16_t>(kCueBitmapId + q), 18);
        const IndexedBitmap mask = raw(static_cast<std::uint16_t>(4010 + q), 6);
        // The RIW rows (negative heights) are already the bottom-up memory
        // order of the bitmap object (0x41d670), which 0x4026f0 rotates.
        cue_sources_[static_cast<std::size_t>(q)] = compose_cue_source(
            blank, cue, mask.pixels, palette_inverse_, palette_weights_);
    }
    cue_sources_loaded_ = true;
}

void GameCoreStub::draw_cue() {
    if (!cue_sources_loaded_) return;
    const CueView& view = cue_control_.view();
    // FUN_00402420: re-render only when the angle changes (+0x84).
    if (!cue_image_valid_ || view.angle != cue_image_angle_) {
        const CueAngle parts = normalize_cue_angle(cue_render_angle(view.angle));
        cue_image_ = rotate_cue(cue_sources_[static_cast<std::size_t>(parts.quadrant)],
                                parts.degrees, cue_key_, cue_palette16_,
                                palette_inverse_);
        cue_image_angle_ = view.angle;
        cue_image_valid_ = true;
    }
    const CuePlacement at = place_cue(view.x, view.y, view.length, view.angle,
                                      cue_diagonal_, cue_image_.width,
                                      cue_image_.height);
    auto* fb = host_->framebuffer.get();
    auto* pixels = fb->pixels();
    if (!pixels) return;
    const int fb_w = fb->width();
    const int fb_h = fb->height();
    const size_t row_bytes = fb->row_bytes();
    // Owner report: in the original the stick is always on top, also over the
    // score panel below the table, so it is not clipped to the table widget.
    for (int row = 0; row < cue_image_.height; ++row) {
        const int dy = at.y + row;
        if (dy < 0 || dy >= fb_h) continue;
        // Same orientation as the bottom-up source bitmaps.
        // Output rows are bottom-up like the source.
        const int src_row = cue_image_.height - 1 - row;
        for (int col = 0; col < cue_image_.width; ++col) {
            const int dx = at.x + col;
            if (dx < 0 || dx >= fb_w) continue;
            const size_t i = static_cast<size_t>(src_row) *
                                 static_cast<size_t>(cue_image_.width) +
                             static_cast<size_t>(col);
            const std::uint8_t a = cue_image_.alpha[i];
            if (a == 0) continue;
            auto* p = pixels + static_cast<size_t>(dy) * row_bytes +
                      static_cast<size_t>(dx) * 4;
            std::uint8_t index = cue_image_.index[i];
            if (a < kAlphaOpaque) {
                const std::uint32_t key = (std::uint32_t{p[0]} << 16) |
                                          (std::uint32_t{p[1]} << 8) | p[2];
                const auto found = palette_index_of_rgb_.find(key);
                if (found == palette_index_of_rgb_.end()) continue;
                index = blend_alpha_index(palette_inverse_, palette_weights_, index,
                                          found->second, a);
            }
            const std::uint8_t* rgb = palette_rgb_.data() + index * 3u;
            p[0] = rgb[0];
            p[1] = rgb[1];
            p[2] = rgb[2];
            p[3] = 255;
        }
    }
}

void GameCoreStub::load_sound(const resources::msf::MsfsArchive& archive,
                              std::span<const std::byte> msf,
                              std::string_view name, Sound& out) {
    const auto index = resources::msf::find_entry_by_name(archive, name);
    if (!index) return;
    std::vector<std::byte> rwav;
    if (resources::msf::extract_entry(msf, archive, *index, rwav) !=
        resources::msf::MsfsError::ok) {
        return;
    }
    resources::audio::DecodedAudio decoded;
    if (resources::audio::decode_rwav(rwav, 22050, decoded) !=
        resources::audio::AudioError::ok) {
        return;
    }
    out.pcm = std::move(decoded.pcm);
    out.sample_rate = decoded.sample_rate;
}

void GameCoreStub::load_sound_by_id(const resources::msf::MsfsArchive& archive,
                                    std::span<const std::byte> msf,
                                    std::uint16_t id, Sound& out) {
    const auto index = resources::msf::find_entry_by_id(archive, id);
    if (!index) return;
    std::vector<std::byte> rwav;
    if (resources::msf::extract_entry(msf, archive, *index, rwav) !=
        resources::msf::MsfsError::ok) {
        return;
    }
    resources::audio::DecodedAudio decoded;
    if (resources::audio::decode_rwav(rwav, 22050, decoded) !=
        resources::audio::AudioError::ok) {
        return;
    }
    out.pcm = std::move(decoded.pcm);
    out.sample_rate = decoded.sample_rate;
}

void GameCoreStub::play_effect(int event, int argument) {
    const auto cue = sound::effect_for_event(
        event, argument, match_.mode() == rules::MatchMode::Diamond);
    if (!cue) return;
    // 0x4093c7: nothing when effects are off (+0xf9); 0x4093e2: nothing
    // without a sound object.
    const Sound& sound = sounds_[static_cast<std::size_t>(cue->index)];
    if (!app_events_.effects_enabled() || !sound.valid()) return;
    // 0x4093e8: a looping sound object (+0x48) goes straight to channel 1.
    // Only the music index is set to loop (0x408341, 0x408acd), and no
    // effect event uses it, so that branch is not reachable here.
    const auto length_ms = static_cast<std::uint32_t>(
        (sound.pcm.size() * 1000 + static_cast<std::size_t>(sound.sample_rate) - 1) /
        static_cast<std::size_t>(sound.sample_rate));
    const auto play = channels_.play(cue->index, cue->priority,
                                     static_cast<std::uint32_t>(now_ms_),
                                     length_ms);    if (play && play->action != sound::ChannelPlay::Action::Queued) {
        start_on_channel(*play);
    }
}

void GameCoreStub::start_on_channel(const sound::ChannelPlay& play) {
    if (!host_ || !host_->audio) return;
    auto& handle = channel_handles_[static_cast<std::size_t>(play.channel)];
    if (play.action == sound::ChannelPlay::Action::Cut && handle >= 0) {
        host_->audio->stop_sound(handle);
    }
    const Sound& sound = sounds_[static_cast<std::size_t>(play.index)];
    handle = host_->audio->play_sound(sound.pcm, sound.sample_rate);
}

void GameCoreStub::stop_channel(int channel) {
    // FUN_00418ff0(channel) -> 0x42a3c0.
    if (channel == sound::kMusicChannel) {
        app_music_playing_ = false;  // the shared music channel stops
        if (host_ && host_->audio) host_->audio->stop_music();
        music_playing_ = false;
        return;
    }
    channels_.stop(channel);
    auto& handle = channel_handles_[static_cast<std::size_t>(channel)];
    if (handle >= 0 && host_ && host_->audio) host_->audio->stop_sound(handle);
    handle = -1;
}

void GameCoreStub::apply_sound_settings() {
    // FUN_00409330, also the tail of the constructor (0x40832d..0x4083b2):
    // music on plays the +0xf4 track looping on channel 0 (0x418ef0(1),
    // 0x418e60(0, 0, 0)); music off stops channel 0; effects off stop
    // channels 1..3. Priority 0 on channel 0 never restarts it (0x418e8e),
    // so a playing loop keeps playing and the new request waits behind it.
    if (!host_ || !host_->audio) return;
    const Sound& track = sounds_[static_cast<std::size_t>(music_track_)];
    if (app_events_.music_enabled() && track.valid()) {
        if (!music_playing_) {
            music_playing_ =
                host_->audio->play_music(track.pcm, track.sample_rate, true);
        }
    } else {
        stop_channel(sound::kMusicChannel);
    }
    if (!app_events_.effects_enabled()) {
        for (int ch = 1; ch <= 3; ++ch) stop_channel(ch);
    }
}

// App music object +0x58 (0x418940 loads the RWAV, 0x418ef0(1) loops it and
// 0x418e60(0,0,0) starts it). Sounds 18/19 are RWAV 6000 mainloop / 6001
// introloo, loaded by the game screen constructor. The port shares the single
// music channel with the game screen's track; the exact arbitration between
// the two music objects is UNVERIFIED, so the app track only plays while the
// game screen is not active.
void GameCoreStub::play_app_music(std::uint32_t rwav_id) {
    if (!host_ || !host_->audio) return;
    if (screen() == Screen::table) return;
    int index = -1;
    if (rwav_id == 6000) index = 18;
    if (rwav_id == 6001) index = 19;
    if (index < 0) return;
    const Sound& track = sounds_[static_cast<std::size_t>(index)];
    if (!track.valid()) return;
    app_music_track_ = rwav_id;
    app_music_playing_ =
        host_->audio->play_music(track.pcm, track.sample_rate, true);
}

void GameCoreStub::stop_app_music() {
    if (!app_music_playing_) return;
    app_music_playing_ = false;
    if (host_ && host_->audio) host_->audio->stop_music();
}

// 0x418e60 on the existing object: replay the stored track.
void GameCoreStub::restart_app_music() {
    if (app_music_track_ == 0) return;
    app_music_playing_ = false;
    play_app_music(app_music_track_);
}

void GameCoreStub::tick_sound(std::uint32_t now) {
    // Queued effects whose channel freed up (mixer queue 0x429800).
    for (const auto& play : channels_.due(now)) start_on_channel(play);
    // One-shot timer of event 0x41 (tick 0x4083c0: start + 0xbc2 <= now)
    // posts 0x4f: stop channel 0, track 0xc, play it if music is on
    // (0x408a7b..0x408ae5).
    if (bonus_music_at_ && static_cast<std::int32_t>(now - *bonus_music_at_) >= 0) {
        bonus_music_at_.reset();
        stop_channel(sound::kMusicChannel);
        music_track_ = sound::kBonusTrack;
        apply_sound_settings();
        start_bonus_round();
    }
    // One-shot timer of event 0x4a (tick 0x4083c0): posts 0x4e, which hides
    // widget 0x3109 and sends 0x5d, the request for screen 0x2006 (Hall of
    // Fame, not ported yet: the table stays as it is).
    if (diamond_over_at_ && static_cast<std::int32_t>(now - *diamond_over_at_) >= 0) {
        diamond_over_at_.reset();
        hall_of_fame_requested_ = true;
        // Event 0x5d requests screen 0x2006. Leaving it returns to the menu:
        // the original's return path is not traced yet.
        enter_hall_of_fame();
        if (host_ && host_->logger) {
            host_->logger->log("Event 0x5d: Hall of Fame");
        }
    }
    // Event 0x51 (0x4090a1), numbers only. The timer 0x3142 repeats every
    // 500 ms (interval 0x1f4 at 0x408c87, repeat flag +0x28 = 1 at 0x408ca6),
    // so the diamond points visibly count down while the clock runs.
    if (bonus_refresh_at_ && static_cast<std::int32_t>(now - *bonus_refresh_at_) >= 0) {
        panel_.refresh(match_, false, true, false, false, -1, false, now);
        bonus_refresh_at_ = now + 500;
    }
}

void GameCoreStub::on_diamond_game_over() {
    // Event 0x4a (0x408f1f): the final points (0x4050f0(0)) go to the Hall of
    // Fame object: 0x409c90 inserts ("Player", points, 1) when points > 0,
    // then posts event 0x63 with the rank and, when the rank is valid,
    // event 0x62. Those events belong to the Hall of Fame screen 0x2006,
    // which is not ported.
    const int points = panel_.points_for(
        match_, match_.current_player(), static_cast<std::uint32_t>(now_ms_));
    hof_pending_rank_ = -1;  // event 0xc precedes the insert (0x409c90); UNVERIFIED
    if (points > 0) {
        const int rank = high_scores_.insert("Player", points, 1);
        hof_pending_rank_ = rank;  // event 0x63 stores the rank (0x40aa0a)
    }
    // 0x408f42..0x408f53: the same handler looks up the repeating 500 ms
    // refresh timer 0x3142 (0x42abe0) and marks it finished (+0x18 = 1), so the
    // time-based points stop counting down once the round is over.
    bonus_refresh_at_.reset();
    // Then the table shows the banner 0x145a at (0xbc, 0x29) on layer 3
    // (0x4103a0), channel 0 stops and music 0xe starts (0x408fd7..0x409047),
    // and a 6000 ms timer posts 0x4e.
    diamond_banner_ = true;
    stop_channel(sound::kMusicChannel);
    music_track_ = sound::kDiamondOverTrack;
    apply_sound_settings();
    diamond_over_at_ = static_cast<std::uint32_t>(now_ms_) + sound::kDiamondOverDelayMs;
    hall_of_fame_requested_ = false;
}

void GameCoreStub::start_bonus_round() {
    diamond_banner_ = false;
    diamond_over_at_.reset();
    // Event 0x4f (0x408b14..0x408cf8): the points of the current player
    // (vtable+0xbc(1)) are carried into a new diamond table (0x403c00,
    // mode 2, same rectangle): player 0's +0xc8 = points, +0xcc = 0
    // (vtable+0xc0, 0x40b8c0). Message 0x1397, empty pocketed row, and a
    // 500 ms one-shot timer that posts 0x51.
    // UNVERIFIED: where the diamond rack is built (0x404950) is taken from the
    // game-screen constructor path (start_table); see HANDOFF.
    const int carried = match_.panel(match_.current_player()).points(true);
    table_mode_ = rules::MatchMode::Diamond;
    sim_.set_mode(static_cast<int>(table_mode_));
    match_ = rules::Match{table_mode_, &sim_};
    install_match_handlers();
    cue_control_ = CueControl{};
    cue_control_.set_rect({kTableX, kTableY, kTableX + kTableWidth,
                           kTableY + kTableHeight});
    match_.new_rack(rng_);
    match_.panel(0).rating = static_cast<float>(carried);
    match_.panel(0).penalty = 0.0f;
    sim_time_ = 0.0;
    explosion_active_ = false;
    state_.game_over = false;
    state_.bonus_round = true;
    const auto now = static_cast<std::uint32_t>(now_ms_);
    panel_.begin_bonus_round(now);
    bonus_refresh_at_ = now + 500;
}

void GameCoreStub::update(float delta_seconds) {
    if (!state_.running || paused_) return;

    accumulator_ += delta_seconds;
    const float step = 1.0f / 60.0f;

    while (accumulator_ >= step) {
        state_.frame++;
        accumulator_ -= step;

        if (state_.frame % 600 == 0 && state_.players == 1) {
            state_.turn_count++;
        }
    }

    // GetTickCount stand-in, shared by every screen.
    now_ms_ += static_cast<double>(delta_seconds) * 1000.0;
    if (screen() == Screen::table) {
        update_table(delta_seconds);
    } else if (screen() == Screen::intro) {
        update_intro();
    } else if (screen() == Screen::hall_of_fame) {
        update_hall_of_fame();
    }
}

// -- Playable table slice (T021) --------------------------------------------

void GameCoreStub::start_table() {
    // New rack (FUN_00404950): bonus pockets, groups and physics
    rng_.seed(1);
    // The widget exists before the rack: 0x404950 ends with its +0xdc call.
    cue_control_ = CueControl{};
    // The game screen creates the table object 0x301c at (0x33, 0x14) with
    // size 0x220 x 0x12f (0x407bb2..0x407bcb); its widget at +0x1c keeps
    // left/top/right/bottom at +0x30..+0x3c (0x419530: right = x + w).
    // The cue widget is a child at (0, 0) with the same size (0x403d7e..
    // 0x403d9d). The hit test 0x4053a0 adds the parent offsets (0x419fb0)
    // and includes the right and bottom edges. The game screen is assumed
    // to sit at the window origin.
    cue_control_.set_rect({kTableX, kTableY, kTableX + kTableWidth,
                           kTableY + kTableHeight});
    // 0x407b6a..0x407c04: the game screen creates a new table object
    // (0x403c00) whose mode follows the one-player flag; the table passes
    // the mode to its simulator (0x40d930).
    table_mode_ = rules::table_mode_for(state_.players == 1);
    sim_.set_mode(static_cast<int>(table_mode_));
    match_ = rules::Match{table_mode_, &sim_};
    install_match_handlers();
    match_.new_rack(rng_);
    sim_time_ = 0.0;
    state_.game_over = false;
    table_started_ = true;
    explosion_active_ = false;
    diamond_banner_ = false;
    diamond_over_at_.reset();
    hall_of_fame_requested_ = false;
    // End of the game screen constructor (0x408383..0x40839b): message
    // priority -1, then 0x4094b0(1, 1, 1, 1, -1, 0).
    panel_ = panel::GamePanel{static_cast<std::uint32_t>(now_ms_)};
    panel_.refresh(match_, true, true, true, true, -1, false,
                   static_cast<std::uint32_t>(now_ms_));
    // Constructor sound setup: 0x418fd0 stops every channel, 0x418f20(4, 0)
    // opens four with priority 0, +0xf4 = 0x12, then the music starts
    // (0x408332).
    for (int ch = 0; ch < sound::kChannelCount; ++ch) stop_channel(ch);
    channels_.reset_priorities();
    music_track_ = sound::kMusicTrack;
    bonus_music_at_.reset();
    bonus_refresh_at_.reset();
    apply_sound_settings();
    if (host_ && host_->logger) {
        host_->logger->log(" Table started (mode " +
                           std::to_string(static_cast<int>(table_mode_)) +
                           ", " + std::to_string(state_.players) +
                           " player(s))");
    }
}

void GameCoreStub::start_new_game() {
    // The menu's 0x314c/0x3151/0x3152 actions request screen 0x2000.
    // A request for the already active screen does not construct a new rack;
    // when the game screen is created, it uses app setting +0xe4.
    state_.scores[0] = 0;
    state_.scores[1] = 0;
    state_.turn_count = 0;
    state_.current_player = 0;
    state_.players = app_events_.one_player() ? 1 : 2;
    paused_ = false;
    show_screen(Screen::table);
    start_table();
}

void GameCoreStub::update_table(float delta_seconds) {
    if (!table_started_) {
        start_table();
    }

    const auto now = static_cast<std::uint32_t>(now_ms_);
    tick_sound(now);
    const physics::Ball* white = sim_.ball_at(0);

    // Aiming and ball in hand start from the table's calls (+0xe0, +0xdc)
    // through the cue handler set in init().

    // Per-frame cue update (0x40424d, force = 0).
    // The cue object's +0x8c is shared with the bonus offer: the update does
    // nothing in states 2 and 4 and only previews the pick in state 3
    // (0x40bbf0 -> 0x40c038). The port keeps the two models apart, so the
    // cue is skipped while the current player is in one of them.
    CueEvents events;
    if (bonus_choice_active()) {
        if (match_.bonus_choice_state() == 3) {
            // 0x40c068: the ball under the cursor (0x40f0c0).
            const physics::Ball* hit = sim_.find_ball_near(
                {static_cast<float>(last_mouse_x_),
                 static_cast<float>(last_mouse_y_)});
            match_.hover_bonus_ball(hit != nullptr ? hit->number : -1,
                                    hit != nullptr ? hit->group : 0);
        }
    } else {
        events =
            cue_control_.update(white, last_mouse_x_, last_mouse_y_, now, false);
    }
    if (events.hand_moved) {
        // 0x40c010: simulator ball 0, vtable +0x10 = 0x40d7c0 (teleport).
        if (physics::Ball* cue = sim_.ball_at(0)) {
            cue->teleport({static_cast<float>(events.hand_x),
                           static_cast<float>(events.hand_y)});
        }
    }
    if (events.shot) {
        // Event 0x2f → 0x403f75: velocity (-cos, -sin) × force.
        const CueView& view = cue_control_.view();
        // 0x40be72..0x40be84: the player object counts the stroke (+0xb0)
        // before it sends 0x2f; the game screen then refreshes the
        // counters (0x408770).
        ++match_.panel(match_.current_player()).shots;
        panel_.on_event(match_, 0x2f, 0, false, now);
        play_effect(0x2f, 0);  // 0x408773
        if (match_.shoot(view.angle, view.force) && host_ && host_->logger) {
            host_->logger->log(" Shot: force " +
                               std::to_string(static_cast<int>(view.force)));
        }
    }

    panel_.tick(now);  // number widgets, real-time timer (0x417360)
    update_explosion(delta_seconds);

    // Advance simulation during stroke (0x4041d0: tick while the
    // stroke is in progress; resolution occurs when everything stops).
    if (match_.shot_in_progress()) {
        sim_time_ += delta_seconds;
        if (!sim_.step(sim_time_)) {
            match_.on_shot_ended();
            state_.current_player = match_.current_player();
        }
    }
}

void GameCoreStub::fill_black() {
    auto* fb = host_->framebuffer.get();
    auto* pixels = fb->pixels();
    if (!pixels) return;

    const size_t total = static_cast<size_t>(fb->height()) *
                         static_cast<size_t>(fb->row_bytes());
    std::memset(pixels, 0, total);
    for (size_t i = 3; i < total; i += 4) {
        pixels[i] = 255;
    }
}

void GameCoreStub::draw_bitmap(const Bitmap& bitmap, int x, int y) {
    if (!bitmap.valid()) return;

    auto* fb = host_->framebuffer.get();
    auto* pixels = fb->pixels();
    if (!pixels) return;

    const int fb_w = fb->width();
    const int fb_h = fb->height();
    const size_t row_bytes = fb->row_bytes();

    for (int row = 0; row < bitmap.height; ++row) {
        const int dst_y = y + row;
        if (dst_y < 0 || dst_y >= fb_h) continue;

        const int src_y = bitmap.bottom_up ? (bitmap.height - 1 - row) : row;
        const std::uint8_t* src_row =
            bitmap.rgba.data() +
            static_cast<size_t>(src_y) * static_cast<size_t>(bitmap.width) * 4;
        auto* dst_row = pixels + static_cast<size_t>(dst_y) * row_bytes;

        for (int col = 0; col < bitmap.width; ++col) {
            const int dst_x = x + col;
            if (dst_x < 0 || dst_x >= fb_w) continue;

            const std::uint8_t* src = src_row + static_cast<size_t>(col) * 4;
            std::uint8_t* dst = dst_row + static_cast<size_t>(dst_x) * 4;
            dst[0] = src[0];
            dst[1] = src[1];
            dst[2] = src[2];
            dst[3] = src[3];
        }
    }
}

void GameCoreStub::draw_bitmap_region(const Bitmap& bitmap, int x, int y,
                                      int width, int height, int src_x,
                                      int src_y, bool keyed) {
    if (!bitmap.valid() || width <= 0 || height <= 0) return;

    auto* fb = host_->framebuffer.get();
    auto* pixels = fb->pixels();
    if (!pixels) return;

    const int fb_w = fb->width();
    const int fb_h = fb->height();
    const size_t row_bytes = fb->row_bytes();
    const int columns = std::min(width, bitmap.width - src_x);
    const int rows = std::min(height, bitmap.height - src_y);

    for (int row = 0; row < rows; ++row) {
        const int dst_y = y + row;
        if (dst_y < 0 || dst_y >= fb_h) continue;

        // FUN_0041b260 blits the bitmap at absolute_rect - (source_x,
        // source_y); a bottom-up bitmap reads the same visual row from
        // height - 1 - row.
        const int visual_row = src_y + row;
        const int source_row =
            bitmap.bottom_up ? (bitmap.height - 1 - visual_row) : visual_row;
        const std::uint8_t* src_row =
            bitmap.rgba.data() +
            static_cast<size_t>(source_row) * static_cast<size_t>(bitmap.width) * 4;
        auto* dst_row = pixels + static_cast<size_t>(dst_y) * row_bytes;

        for (int col = 0; col < columns; ++col) {
            const int dst_x = x + col;
            if (dst_x < 0 || dst_x >= fb_w) continue;

            const std::uint8_t* src =
                src_row + static_cast<size_t>(src_x + col) * 4;
            if (keyed && bitmap.is_key(src)) continue;
            std::uint8_t* dst = dst_row + static_cast<size_t>(dst_x) * 4;
            dst[0] = src[0];
            dst[1] = src[1];
            dst[2] = src[2];
            dst[3] = src[3];
        }
    }
}

void GameCoreStub::render() {
    if (!host_ || !host_->framebuffer) return;
    update_cursor();

    fill_black();

    if (screen() == Screen::menu) {
        render_menu();
    } else if (screen() == Screen::intro) {
        render_intro();
    } else if (screen() == Screen::hall_of_fame) {
        render_hall_of_fame();
    } else if (screen() == Screen::about) {
        render_about();
    } else if (screen() == Screen::controls) {
        render_controls();
    } else if (screen() == Screen::wedstrijd) {
        render_wedstrijd();
    } else {
        if (table_.valid()) {
            draw_bitmap(table_, 0, 0);
        } else {
            draw_placeholder();
        }
        render_table();
    }
}

// --- Table rendering (temporary visual: circles + crosshairs) ------

void GameCoreStub::draw_ball(float x, float y, float radius, std::uint8_t r,
                             std::uint8_t g, std::uint8_t b) {
    auto* fb = host_->framebuffer.get();
    auto* pixels = fb->pixels();
    if (!pixels) return;
    const int fb_w = fb->width();
    const int fb_h = fb->height();
    const size_t row_bytes = fb->row_bytes();
    const int cx = static_cast<int>(x);
    const int cy = static_cast<int>(y);
    const int ri = static_cast<int>(radius);
    for (int dy = -ri; dy <= ri; ++dy) {
        const int py = cy + dy;
        if (py < 0 || py >= fb_h) continue;
        for (int dx = -ri; dx <= ri; ++dx) {
            if (dx * dx + dy * dy > ri * ri) continue;
            const int px = cx + dx;
            if (px < 0 || px >= fb_w) continue;
            auto* p = pixels + static_cast<size_t>(py) * row_bytes +
                      static_cast<size_t>(px) * 4;
            p[0] = r;
            p[1] = g;
            p[2] = b;
            p[3] = 255;
        }
    }
}

void GameCoreStub::draw_ball_sprite(const physics::Ball& ball) {
    if (!ball_tables_loaded_ || palette_rgb_.size() < 256 * 3) return;
    auto* fb = host_->framebuffer.get();
    auto* pixels = fb->pixels();
    if (!pixels) return;

    // FUN_00401160 group, FUN_00401a10 texture.
    const int group = ball_sprite_group(ball.number, ball.group);
    const std::size_t slot =
        group == 5 ? 16 : static_cast<std::size_t>(ball.number);
    if (slot >= ball_textures_.size() || ball_textures_[slot].empty()) return;

    // FUN_00401650 offsets from FUN_0040d8a0, then FUN_00401400.
    const TextureOffsets offsets = texture_offsets(ball.current_orientation());
    std::array<std::uint8_t, kBallSpritePixels> sprite{};
    sample_ball_sprite(ball_tables_, ball_textures_[slot], offsets, sprite);
    const SpritePosition corner =
        ball_sprite_position(ball.position.x, ball.position.y);

    const int fb_w = fb->width();
    const int fb_h = fb->height();
    const size_t row_bytes = fb->row_bytes();
    for (int row = 0; row < kBallSpriteSize; ++row) {
        const int py = corner.y + row;
        if (py < 0 || py >= fb_h) continue;
        for (int col = 0; col < kBallSpriteSize; ++col) {
            const int px = corner.x + col;
            if (px < 0 || px >= fb_w) continue;
            // Mask 3260 is read top-down; the bottom-up sprite from row 14 - row.
            const auto mask_i = static_cast<std::size_t>(row * kBallSpriteSize + col);
            const auto i = static_cast<std::size_t>(
                ball_sprite_memory_row(row) * kBallSpriteSize + col);
            const std::uint8_t alpha = ball_tables_.alpha[mask_i];
            if (alpha == 0) continue;
            auto* p = pixels + static_cast<size_t>(py) * row_bytes +
                      static_cast<size_t>(px) * 4;
            std::uint8_t index = sprite[i];
            if (alpha < kAlphaOpaque) {
                // FUN_0041f350 mode 8: blend in palette space. The
                // destination is a palette colour of the 8 bpp screen; read
                // its index back from the exact RGB.
                const std::uint32_t key = (std::uint32_t{p[0]} << 16) |
                                          (std::uint32_t{p[1]} << 8) | p[2];
                const auto found = palette_index_of_rgb_.find(key);
                if (found == palette_index_of_rgb_.end()) continue;
                index = blend_alpha_index(palette_inverse_, palette_weights_,
                                          sprite[i], found->second, alpha);
            }
            const std::uint8_t* rgb = palette_rgb_.data() + index * 3u;
            p[0] = rgb[0];
            p[1] = rgb[1];
            p[2] = rgb[2];
            p[3] = 255;
        }
    }
}

void GameCoreStub::draw_rect(int x, int y, int w, int h, std::uint8_t r,
                             std::uint8_t g, std::uint8_t b) {
    auto* fb = host_->framebuffer.get();
    auto* pixels = fb->pixels();
    if (!pixels) return;
    const int fb_w = fb->width();
    const int fb_h = fb->height();
    const size_t row_bytes = fb->row_bytes();
    for (int row = 0; row < h; ++row) {
        const int py = y + row;
        if (py < 0 || py >= fb_h) continue;
        for (int col = 0; col < w; ++col) {
            const int px = x + col;
            if (px < 0 || px >= fb_w) continue;
            auto* p = pixels + static_cast<size_t>(py) * row_bytes +
                      static_cast<size_t>(px) * 4;
            p[0] = r;
            p[1] = g;
            p[2] = b;
            p[3] = 255;
        }
    }
}

void GameCoreStub::render_table() {
    if (!table_started_) {
        for (const auto& piece : table_pieces_) draw_masked_bitmap(piece);
        return;
    }

    // Table widget children in layer order (lower layers first): pockets
    // 6..11, shadows 11 + i, balls 0x3e - i, highlights 0x3f + i, rails
    // 0x5a..0x5d (FUN_0040f4d0, FUN_0040f760). The original paints equal-layer
    // siblings in reverse insertion order (0x41a200, 0x419600).
    struct Item {
        int layer;
        int kind;  // 0 piece, 1 shadow, 2 ball, 3 highlight, 4 explosion,
                   // 5 called-pocket marker
        int index;
        int insertion_order;
    };
    std::vector<Item> items;
    int insertion_order = 0;
    for (int p = 0; p < static_cast<int>(table_pieces_.size()); ++p) {
        items.push_back({table_pieces_[static_cast<std::size_t>(p)].layer,
                         0, p, insertion_order++});
    }
    // FUN_004100a0: explosion widget at layer 0x59, between the balls
    // (<= 0x3e) and the rails (0x5a..0x5d).
    if (explosion_active_) {
        items.push_back({0x59, 4, 0, insertion_order++});
    }
    // Widget 0x310c of 0x4103a0: bitmap 0x145a, layer 3, child of the table.
    if (diamond_banner_) {
        items.push_back({3, 6, 0, insertion_order++});
    }
    // FUN_00410630: called-pocket marker at layer 0x7fff, drawn over
    // everything else, including the rails and the cue.
    const int called_pocket =
        match_.panel(match_.current_player()).called_pocket;
    const bool has_marker = called_pocket >= 1 && called_pocket <= 6 &&
                            called_pocket - 1 <
                                static_cast<int>(kTablePockets.size()) &&
                            called_pocket_markers_[static_cast<std::size_t>(
                                                        called_pocket > 3 ? 1 : 0)]
                                .bitmap.valid();
    if (has_marker) {
        items.push_back({0x7fff, 5, called_pocket, insertion_order++});
    }
    // On a positive pocket transition the original reparents the ball under
    // bitmap widget 0x3074 and removes its shadow/highlight (0x40f8e0,
    // 0x40fa1b..0x40faaa). The bitmap widget's draw path returns before child
    // traversal (0x419600), so the ball is omitted from rendering.
    for (int n = 0; n < sim_.ball_count(); ++n) {
        const physics::Ball* ball = sim_.ball_at(n);
        if (ball == nullptr) continue;
        if (ball->pocket > 0) continue;
        // FUN_004100a0(param_2 == '\0'): the exploded ball's widget, shadow
        // and highlight are hidden; only the explosion animation remains.
        if (ball->exploded) continue;
        if (ball->position.x < 1.0f && ball->position.y < 1.0f) continue;
        // 0x40f760 inserts the ball widget before its shadow and highlight.
        items.push_back({ball_layer(n), 2, n, insertion_order++});
        items.push_back({ball_shadow_layer(n), 1, n, insertion_order++});
        items.push_back({ball_highlight_layer(n), 3, n, insertion_order++});
    }
    std::stable_sort(items.begin(), items.end(),
                     [](const Item& a, const Item& b) {
                         if (a.layer != b.layer) return a.layer < b.layer;
                         return a.insertion_order > b.insertion_order;
                     });
    for (const Item& item : items) {
        if (item.kind == 0) {
            draw_masked_bitmap(table_pieces_[static_cast<std::size_t>(item.index)]);
            continue;
        }
        if (item.kind == 4) {
            // FUN_004100a0: 55 x 56 frame from the 7-frame sheet.
            const int frame_height =
                explosion_sprite_.bitmap.height / kJokerExplosionFrames;
            draw_masked_part(explosion_sprite_,
                             explosion_frame_ * frame_height, frame_height,
                             explosion_x_, explosion_y_, explosion_y_,
                             explosion_y_ + frame_height);
            continue;
        }
        if (item.kind == 6) {
            const auto banner = panel_bitmaps_.find(0x145a);
            if (banner != panel_bitmaps_.end()) {
                draw_masked_part(banner->second, 0, banner->second.bitmap.height,
                                 kTableX + 0xbc, kTableY + 0x29, kTableY + 0x29,
                                 kTableY + 0x29 + banner->second.bitmap.height);
            }
            continue;
        }
        if (item.kind == 5) {
            // FUN_00410630: DAT_004528fc/DAT_00452914, traced from the
            // original exe (see kCalledPocketMarkerPosition).
            const MaskedBitmap& marker = called_pocket_markers_[
                static_cast<std::size_t>(item.index > 3 ? 1 : 0)];
            // 0x4106a0: the marker's parent is the table widget (push esi),
            // so its (x, y) are relative to the table origin, like the
            // pocket pieces (kTableX + spec.x).
            const auto [rx, ry] =
                kCalledPocketMarkerPosition[static_cast<std::size_t>(item.index - 1)];
            const int mx = kTableX + rx;
            const int my = kTableY + ry;
            draw_masked_part(marker, 0, marker.bitmap.height, mx, my, my,
                             my + marker.bitmap.height);
            continue;
        }
        const physics::Ball& ball = *sim_.ball_at(item.index);
        if (item.kind == 2) {
            // Recovered 15 × 15 sprite (FUN_00401650 + FUN_00401400).
            draw_ball_sprite(ball);
            continue;
        }
        // FUN_0040f8e0: offsets from the ball widget's absolute top-left.
        const SpritePosition corner =
            ball_sprite_position(ball.position.x, ball.position.y);
        const auto bx = static_cast<std::int16_t>(corner.x);
        const auto by = static_cast<std::int16_t>(corner.y);
        MaskedBitmap& overlay = item.kind == 1 ? ball_shadow_ : ball_highlight_;
        const WidgetPoint at = item.kind == 1 ? ball_shadow_position(bx, by)
                                              : ball_highlight_position(bx, by);
        overlay.x = at.x;
        overlay.y = at.y;
        draw_masked_bitmap(overlay);
    }
    // Cue view (FUN_00402420 / FUN_004026f0). PROVISIONAL: the cue is shown
    // in states 5..7; when the original hides the view (vtable +0x7c(0)) and
    // its layer against the rails are not traced.
    // Owner report: the stick is always on top, so it is drawn after the score
    // panel (draw_panel) instead of under it. The original layer is not traced.
    draw_panel();

    const CueState cue_state = cue_control_.state();
    if (cue_state == CueState::Aim || cue_state == CueState::Charge ||
        cue_state == CueState::Stroke) {
        draw_cue();
    }
}

void GameCoreStub::draw_placeholder() {
    auto* fb = host_->framebuffer.get();
    auto* pixels = fb->pixels();
    if (!pixels) return;

    const int w = fb->width();
    const int h = fb->height();
    const size_t row_bytes = fb->row_bytes();

    for (int y = 0; y < h; ++y) {
        auto* row = pixels + static_cast<size_t>(y) * row_bytes;
        for (int x = 0; x < w; ++x) {
            row[static_cast<size_t>(x) * 4] = 20;
            row[static_cast<size_t>(x) * 4 + 1] = 80;
            row[static_cast<size_t>(x) * 4 + 2] = 40;
            row[static_cast<size_t>(x) * 4 + 3] = 255;
        }
    }

    const int ball_x = w / 4;
    const int ball_y = h / 2;
    const int ball_r = 10;
    for (int dy = -ball_r; dy <= ball_r; ++dy) {
        for (int dx = -ball_r; dx <= ball_r; ++dx) {
            if (dx * dx + dy * dy > ball_r * ball_r) continue;
            const int px = ball_x + dx;
            const int py = ball_y + dy;
            if (px < 0 || px >= w || py < 0 || py >= h) continue;
            auto* p = pixels + static_cast<size_t>(py) * row_bytes +
                      static_cast<size_t>(px) * 4;
            p[0] = 255;
            p[1] = 255;
            p[2] = 255;
            p[3] = 255;
        }
    }
}

// --- Menu screen (0x410c20, 0x413460, 0x40a4a0) ---------------------------

const GameCoreStub::Bitmap* GameCoreStub::menu_bitmap(
    std::uint16_t id) const {
    switch (id) {
    case menu::kMenuTabBitmap:
        return &menu_tab_;
    case menu::kMenuOffUp:
        return &menu_off_up_;
    case menu::kMenuOffHi:
        return &menu_off_hi_;
    case menu::kMenuOnUp:
        return &menu_on_up_;
    case menu::kMenuOnHi:
        return &menu_on_hi_;
    default: {
        const auto found = wedstrijd_bitmaps_.find(id);
        return found != wedstrijd_bitmaps_.end() ? &found->second : nullptr;
    }
    }
}

// 0x410c20: background 5100 (menu8grn) at (0, 0), then the Menu tab 0x311c,
// the catcher 0x3118 and the panel 0x311d in layer order. FUN_00419600
// skips hidden subtrees, so the panel art appears only while it is open.
void GameCoreStub::render_menu() {
    if (!menu_background_.valid()) {
        draw_placeholder();
        return;
    }
    draw_bitmap(menu_background_, 0, 0);
    draw_menu_overlay();
}

// HANDOFF: "every screen except the game screen and the intro creates"
// this furniture, so it paints only over the idle menu background, not
// the table (the game screen's own Menu entry is untraced; N/P/Q remain).
void GameCoreStub::draw_menu_overlay() {
    if (!menu_root_) return;
    menu_root_->visit_paint_order([this](const Widget& node) {
        const std::uint16_t bitmap_id = node.paint_bitmap();
        if (bitmap_id == 0) return;
        const Bitmap* bitmap = menu_bitmap(bitmap_id);
        if (bitmap == nullptr || !bitmap->valid()) return;
        const WidgetRect rect = node.absolute_rect();
        draw_bitmap_region(*bitmap, rect.left, rect.top, rect.width(),
                           rect.height(), node.paint_source_x(),
                           node.paint_source_y());
    });
}

// --- Hall of Fame screen 0x2006 ------------------------------------------

// Text draw of 0x431840 into the RGBA framebuffer: every atlas pixel is
// copied through the RCX palette (opaque, see the UNVERIFIED note in
// docs/HANDOFF.md). Rows of the RIW are stored bottom-up.
void GameCoreStub::draw_text(std::string_view text, int x, int top,
                            const std::vector<std::uint8_t>* atlas_override) {
    const std::vector<std::uint8_t>& atlas =
        atlas_override != nullptr ? *atlas_override : font_atlas_;
    if (!host_ || !host_->framebuffer || atlas.empty() ||
        palette_rgb_.size() < 256 * 3) {
        return;
    }
    auto* fb = host_->framebuffer.get();
    auto* pixels = fb->pixels();
    if (!pixels) return;
    const int fb_w = fb->width();
    const int fb_h = fb->height();
    const size_t row_bytes = fb->row_bytes();
    const int atlas_width = font_metrics_.atlas_width();
    const int height = font_metrics_.height;
    for (const font::Glyph& glyph : font_metrics_.layout_text(text, x)) {
        for (int row = 0; row < height; ++row) {
            const int py = top + row;
            if (py < 0 || py >= fb_h) continue;
            const int memory_row = height - 1 - row;
            for (int column = 0; column < glyph.width; ++column) {
                const int px = glyph.x + column;
                if (px < 0 || px >= fb_w) continue;
                const size_t at =
                    static_cast<size_t>(memory_row) * static_cast<size_t>(atlas_width) +
                    static_cast<size_t>(glyph.source_x + column);
                if (at >= atlas.size()) continue;
                const std::uint8_t index = atlas[at];
                auto* dst = pixels + static_cast<size_t>(py) * row_bytes +
                            static_cast<size_t>(px) * 4;
                dst[0] = palette_rgb_[static_cast<size_t>(index) * 3];
                dst[1] = palette_rgb_[static_cast<size_t>(index) * 3 + 1];
                dst[2] = palette_rgb_[static_cast<size_t>(index) * 3 + 2];
                dst[3] = 255;
            }
        }
    }
}

// Number widget paint (0x417070) of the Hall of Fame: digit i at x + 14·i.
void GameCoreStub::draw_hof_number(const panel::NumberWidget& number, int x,
                                  int y) {
    const auto digits = panel_bitmaps_.find(panel::kDigitsBitmap);
    if (digits == panel_bitmaps_.end()) return;
    const MaskedBitmap& sheet = digits->second;
    const int frame_h = sheet.bitmap.height / panel::kDigitFrames;
    for (int i = 0; i < number.digits(); ++i) {
        const panel::NumberWidget::Digit d = number.digit(i);
        draw_masked_part(sheet, d.value * frame_h, frame_h, x + 14 * i,
                         y + d.y_offset, y, y + frame_h);
    }
}

void GameCoreStub::enter_hall_of_fame() {
    show_screen(Screen::hall_of_fame);
    // 0x417b44: +0xb4 = 0 then event 0x5a(0x1013): show the first entry.
    hof_count_ = 0;
    for (int rank = 0; rank < highscore::kSlots; ++rank) {
        if (high_scores_.entry(rank).score > 0) ++hof_count_;
    }
    hof_shown_ = 0;
    hof_reveal_at_.reset();
    hof_number_active_.fill(false);
    // 0x417a37: event 8 returns the pending rank into +0xb4/+0xb8; a rank of 0
    // or more creates the name field (0x417aea) with the entry's name.
    hof_edit_rank_ = -1;
    if (hof_pending_rank_ >= 0 && hof_pending_rank_ < hof_count_) {
        hof_edit_rank_ = hof_pending_rank_;
        hof_edit_ = nameentry::NameEdit(high_scores_.entry(hof_edit_rank_).name,
                                        &font_metrics_);
    }
    reveal_next_hof_entry();
}

// 0x417dad shows widgets 0x3157.. once every entry has been revealed.
bool GameCoreStub::hof_edit_visible() const {
    return hof_edit_rank_ >= 0 && hof_shown_ >= hof_count_;
}

// Keys typed into the field (0x4185f0) and the Enter commit (0x417e4b).
void GameCoreStub::handle_hof_text() {
    if (!host_ || !host_->input) return;
    const auto typed = host_->input->take_typed_chars();
    if (!hof_edit_visible()) return;
    for (const std::uint8_t ch : typed) {
        if (hof_edit_.key(ch) == nameentry::Result::Submit) {
            commit_hof_name();
            break;
        }
    }
}

// Event 0x5c (0x417e91): the text becomes the entry's name (0x412850, which
// recomputes the code), the ini is saved (0x411fc0), the edit rank is -1
// again and the name bitmap is rebuilt from the text.
void GameCoreStub::commit_hof_name() {
    if (hof_edit_rank_ < 0) return;
    high_scores_.rename(hof_edit_rank_, hof_edit_.text());
    save_high_scores();
    hof_edit_rank_ = -1;
}

void GameCoreStub::reveal_next_hof_entry() {
    // 0x417c83: if selection < count, show that entry and advance; the timer
    // 0x1013 (0xc8 ms) repeats it through event 0x22. The number widget
    // 0x313e+rank then counts up from 0 (0x4171e0 with the count-up flag).
    if (hof_shown_ < hof_count_) {
        const auto rank = static_cast<std::size_t>(hof_shown_);
        const auto now = static_cast<std::uint32_t>(now_ms_);
        hof_numbers_[rank] =
            panel::NumberWidget(panel::kHofScoreX, panel::kHofEntryY[rank], 3,
                                panel::kHofDigits, 0x32, now);
        (void)hof_numbers_[rank].set_value(high_scores_.entry(hof_shown_).score,
                                          false);
        hof_number_active_[rank] = true;
        ++hof_shown_;
    }
    if (hof_shown_ < hof_count_) {
        hof_reveal_at_ = static_cast<std::uint32_t>(now_ms_) + 0xc8;
    } else {
        hof_reveal_at_.reset();
    }
}

void GameCoreStub::update_hall_of_fame() {
    const auto now = static_cast<std::uint32_t>(now_ms_);
    for (std::size_t i = 0; i < hof_number_active_.size(); ++i) {
        if (hof_number_active_[i]) hof_numbers_[i].tick(now);
    }
    if (hof_reveal_at_ &&
        static_cast<std::int32_t>(now - *hof_reveal_at_) >= 0) {
        hof_reveal_at_.reset();
        reveal_next_hof_entry();
    }
}

void GameCoreStub::render_hall_of_fame() {
    // 0x417580: bitmap 1000 at (0,0) layer 1, 5100 at (0,0) layer 2 and 5110
    // at (0x86,0x11) layer 2 (equal layers: the older 5110 paints last).
    if (table_.valid()) {
        draw_bitmap(table_, 0, 0);
    } else {
        draw_placeholder();
    }
    if (menu_background_.valid()) draw_bitmap(menu_background_, 0, 0);
    if (hof_.valid()) draw_bitmap(hof_, 0x86, 0x11);
    // Scores: number widgets 0x313e+i at x 0x15e, y 0x453c28[i].
    // Names: bitmap 0x3147+rank at x 0xb4 (the y argument is INFERRED from
    // the constructor's widget call order; see docs/HANDOFF.md).
    for (int rank = 0; rank < hof_shown_ && rank < highscore::kSlots; ++rank) {
        const highscore::Entry& entry = high_scores_.entry(rank);
        if (entry.score <= 0) continue;
        const auto slot = static_cast<std::size_t>(rank);
        const int y = panel::kHofEntryY[slot];
        if (rank == hof_edit_rank_ && hof_edit_visible()) {
            // Field 0x3157 at layer 0x64: the text in the letterss atlas
            // (0x417a10). Caret and selection colours are not drawn.
            draw_text(hof_edit_.text(), nameentry::kEditX, y, &font_small_atlas_);
        } else {
            draw_text(entry.name, panel::kHofNameX, y);
        }
        if (hof_number_active_[slot]) {
            draw_hof_number(hof_numbers_[slot], panel::kHofScoreX, y);
        }
    }
    draw_menu_overlay();
}

// -- Intro screen 0x2007 ------------------------------------------------------

void GameCoreStub::start_intro() {
    if (!host_) return;
    // Constructor 0x4148f0: black canvas, bitmap widget 0x3001, intro1 kept at
    // screen +0x70. Event 2 (first activation, 0x414bbc) then enters the 0x22
    // body with +0x2c = 0x1002.
    intro_machine_ = intro::IntroStateMachine{};
    intro_elements_.clear();
    intro_timer_at_.reset();
    intro_canvas_ = 0;
    intro_mouse_down_ = false;
    intro_active_ = true;
    show_screen(Screen::intro);
    intro_advance();
}

// 0x414c0a: advance the state machine and run the state body.
void GameCoreStub::intro_advance() {
    const std::uint32_t previous = intro_machine_.state();
    const std::uint32_t now = static_cast<std::uint32_t>(now_ms_);
    const intro::Step step = intro_machine_.advance(false);

    // 0x414c74..0x414d82: at 0x100c/0x1010 the elements 0x100b (or 0x1010) and
    // 0x100f jump to their final state, then every element is disabled
    // (0x42e610(0)). They stay on screen until the canvas is replaced.
    if (previous == 0x100b || previous == 0x100f) {
        for (IntroElement& element : intro_elements_) {
            const std::uint32_t id = element.plan.id;
            const bool listed = id == 0x100b || id == 0x100f ||
                                (previous == 0x100f && id == 0x1010);
            if (listed && element.timeline.current() < element.timeline.total()) {
                element.timeline.complete();
                element.painted = true;
            }
        }
        for (IntroElement& element : intro_elements_) element.timeline.disable();
    }

    switch (step.body) {
    case intro::Body::delay:
        intro_timer_at_ = now + step.timer_ms;  // 0x414dc6, event 0x55
        break;
    case intro::Body::fullscreen:
        // 0x414e40: the widget bitmap becomes intro2/intro5, which repaints
        // the whole widget and drops every element drawn on top.
        intro_canvas_ = step.bitmap;
        intro_elements_.clear();
        intro_timer_at_ = now + step.timer_ms;
        break;
    case intro::Body::slide:
    case intro::Body::fade:
    case intro::Body::pair:
        for (int i = 0; i < step.element_count; ++i) {
            const intro::ElementPlan& plan = step.elements[static_cast<std::size_t>(i)];
            IntroElement element;
            element.plan = plan;
            const Bitmap* bitmap = &intro1_;
            switch (plan.bitmap) {
            case 831: bitmap = &intro31_; break;
            case 832: bitmap = &intro32_; break;
            case 841: bitmap = &intro41_; break;
            case 842: bitmap = &intro42_; break;
            default: break;
            }
            element.bitmap = bitmap;
            const intro::Rect rect = intro::element_rect(plan.table_index);
            element.source = plan.bitmap == 0
                                 ? rect
                                 : intro::Rect{0, 0, bitmap->width, bitmap->height};
            // 0x42eb80/0x42e700 tail: the destination is clamped to the size of
            // the source rectangle.
            element.rect = rect;
            element.rect.right = rect.left + std::min(rect.right - rect.left,
                                                      element.source.right - element.source.left);
            element.rect.bottom = rect.top + std::min(rect.bottom - rect.top,
                                                      element.source.bottom - element.source.top);
            if (plan.kind == intro::ElementKind::slide) {
                element.slide = intro::slide_offsets(element.rect, plan.alignment);
            }
            element.timeline = intro::ElementTimeline{plan.duration_ms};
            element.timeline.start(now);  // 0x42e200
            intro_elements_.push_back(element);
        }
        break;
    case intro::Body::end:
        if (step.end_event) {
            // 0x41529e: event 0x59 opens screen 0x2000.
            intro_active_ = false;
            intro_timer_at_.reset();
            request_screen(0x2000);
        }
        break;
    }
}

// 0x4152ce: a click kills the pending timer (0x42abe0(1), +0x18 = 1) and
// enters the 0x22 body itself while the state is at most 0x1012.
void GameCoreStub::intro_click() {
    if (!intro_active_ || intro_machine_.state() > 0x1012) return;
    intro_timer_at_.reset();
    intro_advance();
}

void GameCoreStub::update_intro() {
    if (!intro_active_) return;
    const std::uint32_t now = static_cast<std::uint32_t>(now_ms_);
    // Timer fired: event 0x55 re-enters the 0x22 body (0x4152fd).
    if (intro_timer_at_ && static_cast<std::int32_t>(now - *intro_timer_at_) >= 0) {
        intro_timer_at_.reset();
        intro_advance();
        if (!intro_active_) return;
    }
    // Frame loop 0x42ac20 ticks every active element (0x42e290); a finished
    // element sends event 0x22 with its id.
    for (std::size_t i = 0; i < intro_elements_.size(); ++i) {
        const intro::TickResult result = intro_elements_[i].timeline.tick(now);
        if (result.repaint) intro_elements_[i].painted = true;
        if (result.finished) {
            intro_advance();
            if (!intro_active_) return;
        }
    }
}

void GameCoreStub::handle_intro_input() {
    if (!host_ || !host_->input) return;
    // Widget 0x3001 is a bitmap widget: its mouse-up slot (0x41b4e0) sends
    // event 0x12 up the tree (0x4152ce).
    const bool down = host_->input->mouse_button_pressed(0);
    if (!down && intro_mouse_down_) intro_click();
    intro_mouse_down_ = down;
}

// Blend of draw mode 4 onto the indexed colours of the framebuffer; alpha 0 is
// the destination, 0x3f the source (0x41f350 case 4).
void GameCoreStub::draw_bitmap_region_alpha(const Bitmap& bitmap, int x, int y,
                                            int width, int height, int src_x,
                                            int src_y, std::uint8_t alpha,
                                            bool keyed) {
    if (alpha == 0) return;
    if (alpha >= 0x3f) {
        draw_bitmap_region(bitmap, x, y, width, height, src_x, src_y, keyed);
        return;
    }
    if (!bitmap.valid() || width <= 0 || height <= 0) return;
    auto* fb = host_->framebuffer.get();
    auto* pixels = fb->pixels();
    if (!pixels) return;
    const int columns = std::min(width, bitmap.width - src_x);
    const int rows = std::min(height, bitmap.height - src_y);
    for (int row = 0; row < rows; ++row) {
        const int dst_y = y + row;
        if (dst_y < 0 || dst_y >= fb->height()) continue;
        const int visual_row = src_y + row;
        const int source_row =
            bitmap.bottom_up ? (bitmap.height - 1 - visual_row) : visual_row;
        const std::uint8_t* src_row =
            bitmap.rgba.data() +
            static_cast<std::size_t>(source_row) * static_cast<std::size_t>(bitmap.width) * 4;
        for (int col = 0; col < columns; ++col) {
            const int dst_x = x + col;
            if (dst_x < 0 || dst_x >= fb->width()) continue;
            const std::uint8_t* s = src_row + static_cast<std::size_t>(src_x + col) * 4;
            if (keyed && bitmap.is_key(s)) continue;
            std::uint8_t* d = pixels + static_cast<std::size_t>(dst_y) * fb->row_bytes() +
                              static_cast<std::size_t>(dst_x) * 4;
            const auto key_of = [](const std::uint8_t* p) {
                return (std::uint32_t{p[0]} << 16) | (std::uint32_t{p[1]} << 8) | p[2];
            };
            const auto from = palette_index_of_rgb_.find(key_of(s));
            const auto to = palette_index_of_rgb_.find(key_of(d));
            if (from == palette_index_of_rgb_.end() || to == palette_index_of_rgb_.end()) {
                continue;
            }
            const std::uint8_t index = blend_alpha_index(
                palette_inverse_, palette_weights_, from->second, to->second, alpha);
            const std::uint8_t* rgb = palette_rgb_.data() + index * 3u;
            d[0] = rgb[0];
            d[1] = rgb[1];
            d[2] = rgb[2];
            d[3] = 255;
        }
    }
}

void GameCoreStub::render_intro() {
    // The widget bitmap: black until 0x100a/0x100e/0x1012 replace it.
    if (intro_canvas_ == 802 && intro2_.valid()) draw_bitmap(intro2_, 0, 0);
    if (intro_canvas_ == 804 && intro5_.valid()) draw_bitmap(intro5_, 0, 0);
    // Elements are drawn over it in creation order (UNVERIFIED: the original
    // draws them on the window surface after restoring the widget bitmap
    // under the previous rect; for disjoint rects this is the same picture).
    for (const IntroElement& element : intro_elements_) {
        if (!element.painted || element.bitmap == nullptr) continue;
        const std::uint32_t cur = element.timeline.current();
        const std::uint32_t total = element.timeline.total();
        if (element.plan.kind == intro::ElementKind::slide) {
            const intro::SlidePaint paint = intro::slide_paint(
                element.rect, element.source, element.slide, cur, total, 0, 0);
            draw_bitmap_region(*element.bitmap, paint.dest.left, paint.dest.top,
                               paint.dest.right - paint.dest.left,
                               paint.dest.bottom - paint.dest.top,
                               paint.dest.left - paint.shift_x,
                               paint.dest.top - paint.shift_y, true);
        } else {
            draw_bitmap_region_alpha(
                *element.bitmap, element.rect.left, element.rect.top,
                element.rect.right - element.rect.left,
                element.rect.bottom - element.rect.top, element.source.left,
                element.source.top, intro::fade_alpha(0, cur, total), true);
        }
    }
}

void GameCoreStub::render_about() {
    // 0x40d110 (the +0xa0 activation hook of screen 0x2001): bitmap 0x3001 =
    // 1000 at (0,0) layer 1; 0x3123 = 5110 at (0x86,0x11) layer 2; 0x3124 =
    // 5100 at (0,0) layer 2; 0x3125 = 1800 "aboutpoo" at (0x5e,0xc) layer 3.
    // 5100 is created after 5110, and equal layers paint newest first, so
    // 5110 ends up on top of 5100. The Menu tab 0x311c, catcher 0x3118 and
    // panel 0x311d follow at layers 0x4e21/0x4e1f/0x4e20.
    if (table_.valid()) draw_bitmap(table_, 0, 0);
    if (menu_background_.valid()) draw_bitmap(menu_background_, 0, 0);
    if (hof_.valid()) draw_bitmap(hof_, 0x86, 0x11);
    if (menu_about_texture_.valid()) {
        draw_bitmap(menu_about_texture_, 0x5e, 0xc);
    }
    draw_menu_overlay();
}

// 0x4142e0: the title and buttons exist on this screen only; the pages follow
// the counter (0x414640 jump table).
void GameCoreStub::apply_wedstrijd_widgets() {
    if (!menu_root_) return;
    const bool on = screen() == Screen::wedstrijd;
    const auto set = [this](std::uint16_t id, bool visible) {
        if (Widget* widget = menu_root_->find(id)) widget->set_visible(visible);
    };
    set(wedstrijd::kTitleId, on);
    for (const wedstrijd::ButtonSpec& button : wedstrijd::kButtons) set(button.id, on);
    for (std::size_t i = 0; i < wedstrijd::kPageIds.size(); ++i) {
        set(wedstrijd::kPageIds[i], on && wedstrijd_pager_.page_visible(static_cast<int>(i)));
    }
}

bool GameCoreStub::on_wedstrijd_button(std::uint16_t id) {
    bool changed = false;
    const bool handled = wedstrijd_pager_.on_button(id, changed);
    if (changed) apply_wedstrijd_widgets();
    return handled;
}

void GameCoreStub::render_wedstrijd() {
    // 0x3001 = 1000 at (0,0) layer 1 and 0x3123 = 5100 at (0,0) layer 2, then
    // the widgets of the root in layer order (title, pages, buttons, Menu tab).
    if (table_.valid()) draw_bitmap(table_, 0, 0);
    if (menu_background_.valid()) draw_bitmap(menu_background_, 0, 0);
    draw_menu_overlay();
}

void GameCoreStub::render_controls() {
    // 0x410880 (the +0xa0 activation hook of screen 0x2009): bitmap 0x3001 =
    // 1000 at (0,0) layer 1; 0x3123 = 5100 at (0,0) layer 2; 0x3124 = 5105
    // "controls" at (0x60,0xd) layer 3; Menu tab 0x311c at (0,0x1cd) layer
    // 0x4e21; catcher 0x3118 and panel 0x311d hidden. The hook also sends
    // event 0x56 (hide cursor), which the port does not model.
    if (table_.valid()) draw_bitmap(table_, 0, 0);
    if (menu_background_.valid()) draw_bitmap(menu_background_, 0, 0);
    if (controls_.valid()) draw_bitmap(controls_, 0x60, 0xd);
    draw_menu_overlay();
}

void GameCoreStub::refresh_menu_panel() {
    if (menu_panel_ != nullptr) {
        menu_panel_->refresh(app_events_.one_player(),
                             app_events_.effects_enabled(),
                             app_events_.music_enabled());  // 0x413eb0
    }
}

// Event 0x12 with id 0x311c creates/refreshes panel 0x311d and toggles it
// with the catcher 0x3118; event 0x1a with id 0x3118 hides both (0x40a4a0).
void GameCoreStub::set_menu_panel_open(bool open) {
    menu_panel_open_ = open;
    if (menu_root_ != nullptr) {
        if (Widget* panel = menu_root_->find(menu::kPanelId)) {
            panel->set_visible(open);
        }
        if (Widget* catcher = menu_root_->find(menu::kCatcherId)) {
            catcher->set_visible(open);
        }
    }
    refresh_menu_panel();
}

void GameCoreStub::handle_menu_input() {
    if (!host_ || !host_->input || !menu_root_) return;
    const auto* input = host_->input.get();
    const int x = input->mouse_x();
    const int y = input->mouse_y();

    // Mouse messages reach the widget under the cursor; the pressed widget
    // keeps the capture (0x46aae0) until the release. The widget classes send
    // the app events themselves (0x11/0x12 bitmap, 0x15 button, 0x19/0x1a
    // catcher) up the sink chain.
    const bool down = input->mouse_button_pressed(0);
    if (down && !menu_mouse_down_) {
        menu_captured_ = menu_root_->hit_test(x, y);
        if (menu_captured_ != nullptr) menu_captured_->mouse_down(x, y);
    } else if (!down && menu_mouse_down_) {
        if (menu_captured_ != nullptr) {
            menu_captured_->mouse_up(x, y);
            menu_captured_ = nullptr;
        }
    }
    menu_mouse_down_ = down;
}

// App side of the events the widget tree sends up: 0x40a4a0 cases 0x12 (Menu
// tab), 0x1a (catcher) and 0x15 (panel item).
bool GameCoreStub::handle_app_event(std::uint32_t event, std::uint32_t arg1) {
    switch (event) {
    case 0x12:  // 0x40a865: toggle panel 0x311d and catcher 0x3118
        if (arg1 != menu::kMenuTabId) return false;
        set_menu_panel_open(!menu_panel_open_);
        return true;
    case 0x1a:  // 0x40ac05: hide catcher and panel
        if (arg1 != menu::kCatcherId) return false;
        set_menu_panel_open(false);
        return true;
    case 0x15:  // 0x40a5ec: panel item dispatch
        // The Wedstrijd screen's own handler (0x414640) sees the event first.
        if (screen() == Screen::wedstrijd && on_wedstrijd_button(static_cast<std::uint16_t>(arg1))) {
            return true;
        }
        activate_menu_item(static_cast<std::uint16_t>(arg1));
        return true;
    default:
        return false;
    }
}
void GameCoreStub::activate_menu_item(std::uint16_t item_id) {
    // 0x40a4a0 event 0x15: AppState applies the recovered item table
    // (app_events.h, byte table 0x40ae18). Screen requests go through
    // request_screen, i.e. the real ScreenManager.
    AppHostAdapter host(*this);
    (void)app_events_.dispatch(0x15, item_id, 0, host);
    // The panel mirrors the app flags after every item (0x413eb0).
    refresh_menu_panel();
    // 0x40a2a0 persists the sound settings; its exact call site is not
    // traced, so the port keeps its previous behaviour of saving on a sound
    // toggle.
    if (item_id == menu::kEffectsItemId || item_id == menu::kMusicItemId) {
        save_settings();
    }
}

void GameCoreStub::handle_input() {
    if (!host_ || !host_->input) return;

    const auto* input = host_->input.get();
    using Key = platform::Input::Key;

    // Hall of Fame text field: typed characters, and no global quit key while
    // the field takes text.
    if (screen() == Screen::hall_of_fame) {
        handle_hof_text();
    } else {
        (void)host_->input->take_typed_chars();  // drop text typed outside the field
    }
    const bool text_field = screen() == Screen::hall_of_fame && hof_edit_visible();

    // Global output.
    if (!text_field && input->key_pressed(Key::q)) {
        state_.running = false;
        return;
    }

    if (screen() == Screen::intro) {
        handle_intro_input();
    } else if (screen() == Screen::menu) {
        // 0x40a4a0 event 0x12/0x15/0x1a through the recovered panel. The
        // invented N/Enter/C/1/2/S/M shortcuts were removed with the
        // prototype menu.
        handle_menu_input();
    } else if (screen() == Screen::hall_of_fame || screen() == Screen::about ||
               screen() == Screen::controls || screen() == Screen::wedstrijd) {
        // Port behavior: Escape returns to the menu. Widget 0x3145 is the
        // "Upload" HTML export (0x4180ea -> 0x412d70), not a back button, and
        // is deliberately not ported (see docs/HANDOFF.md). The About
        // screen's key handler (0x410aa0) returns false as well.
        if (input->key_pressed(Key::esc)) {
            show_screen(Screen::menu);
        }
        // The Menu tab and panel are part of every screen (0x410c20), and
        // the app events 0x12/0x15/0x1a are screen independent (0x40a4a0).
        handle_menu_input();
    } else {  // Screen::table
        if (input->key_pressed(Key::esc)) {
            show_screen(Screen::menu);
            table_started_ = false;  // Next New Game rides a new rack
        }
        if (input->key_pressed(Key::p)) {
            paused_ = !paused_;
            if (host_->logger) {
                host_->logger->log(paused_ ? "Paused Game" : "Game resumed");
            }
        }
        if (input->key_pressed(Key::n)) {
            start_table();
        }
        handle_table_input();
    }
}

bool GameCoreStub::bonus_choice_active() const {
    const int state = match_.bonus_choice_state();
    return state >= 2 && state <= 4;
}

std::uint16_t GameCoreStub::bonus_button_at(int x, int y) const {
    // Highest layer first; the hit test is the bitmap rectangle.
    std::uint16_t best = 0;
    int best_layer = -1;
    for (const panel::ClickTarget& target : panel_.click_targets()) {
        const auto found = panel_bitmaps_.find(target.art.bitmap);
        if (found == panel_bitmaps_.end()) continue;
        const Bitmap& bmp = found->second.bitmap;
        if (x < target.art.x || x >= target.art.x + bmp.width ||
            y < target.art.y || y >= target.art.y + bmp.height) {
            continue;
        }
        if (target.art.layer > best_layer) {
            best_layer = target.art.layer;
            best = target.id;
        }
    }
    return best;
}

bool GameCoreStub::handle_bonus_input(int x, int y, bool down) {
    const auto now = static_cast<std::uint32_t>(now_ms_);
    if (down && !mouse_was_down_ && bonus_pressed_id_ == 0) {
        const std::uint16_t hit = bonus_button_at(x, y);
        if (hit != 0) {
            bonus_pressed_id_ = hit;
            panel_.press(hit, x, y, match_);
            return true;
        }
        return false;
    }
    if (bonus_pressed_id_ == 0) {
        return false;
    }
    if (down) {
        (void)panel_.drag_to(x, y);  // 0x42bd30 -> 0x419cc0
        return true;
    }
    const std::uint16_t id = bonus_pressed_id_;
    bonus_pressed_id_ = 0;
    panel_.release(id, bonus_button_at(x, y) == id, match_, now);
    return true;
}

void GameCoreStub::handle_table_input() {
    if (!host_ || !host_->input || !table_started_) return;
    const auto* input = host_->input.get();

    // Mouse messages of the cue widget: move (0x42fc60), left button
    // down (0x40ba50) and up (0x40baa0). Timing uses the same clock as
    // the per-frame update in update_table.
    const int x = input->mouse_x();
    const int y = input->mouse_y();
    if (x != last_mouse_x_ || y != last_mouse_y_) {
        cue_control_.mouse_move(x, y);
        last_mouse_x_ = x;
        last_mouse_y_ = y;
    }
    const auto now = static_cast<std::uint32_t>(now_ms_);
    const bool down = input->mouse_button_pressed(0);
    // Offer buttons and joker buttons sit above the table widget and take
    // the mouse first; while one holds it the cue gets nothing.
    if (handle_bonus_input(x, y, down)) {
        mouse_was_down_ = down;
        return;
    }
    if (bonus_choice_active()) {
        // Cue mouse down acts only in state 5 (0x40ba71) and mouse up in 6
        // and 1: nothing happens in the offer states 2, 3 and 4.
        mouse_was_down_ = down;
        return;
    }
    if (down && !mouse_was_down_) {
        // The button goes to the widget under the cursor; the cue widget
        // takes the capture (0x46aae0) at 0x40ba61.
        if (cue_control_.rect().contains(x, y)) {
            cue_control_.mouse_down(now);
            cue_captured_ = true;
        }
    } else if (!down && mouse_was_down_ && cue_captured_) {
        cue_captured_ = false;
        const CueEvents released = cue_control_.mouse_up(x, y, now);
        // 0x40bb5a: the ball in hand is dropped only where it overlaps no
        // other ball (0x40f030); then 0x42 reaches the table (0x404045).
        if (released.hand_release && sim_.can_place(0)) {
            match_.on_ball_placed();
        }
    }
    mouse_was_down_ = down;
}

GameState GameCoreStub::state() const {
    return state_;
}

void GameCoreStub::reset() {
    state_.scores[0] = 0;
    state_.scores[1] = 0;
    state_.turn_count = 0;
    state_.frame = 0;
    state_.game_over = false;
    state_.bonus_round = false;
    show_screen(Screen::menu);
}

void GameCoreStub::shutdown() {
    // Destructor of the hi-score object (0x411ae0): save it first.
    save_high_scores();
    state_.running = false;
    if (host_ && host_->logger) {
        host_->logger->log(" Pool 'm Up port - closing core");
    }
}

std::unique_ptr<GameCore> create_game_core() {
    return std::make_unique<GameCoreStub>();
}

} // namespace poolup::game
