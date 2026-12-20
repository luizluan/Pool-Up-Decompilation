#ifndef POOLUP_GAME_GAME_CORE_STUB_H
#define POOLUP_GAME_GAME_CORE_STUB_H

#include <poolup/game_core.h>
#include <poolup/game/app_state.h>
#include <poolup/game/ball_sprite.h>
#include <poolup/game/cue_control.h>
#include <poolup/game/cue_sprite.h>
#include <poolup/game/cursor.h>
#include <poolup/game/game_panel.h>
#include <poolup/game/font.h>
#include <poolup/game/name_entry.h>
#include <poolup/game/game_sound.h>
#include <poolup/game/high_score.h>
#include <poolup/game/intro.h>
#include <poolup/game/menu.h>
#include <poolup/game/physics.h>
#include <poolup/game/rules.h>
#include <poolup/game/screen_catalog.h>
#include <poolup/game/screen_manager.h>
#include <poolup/game/wedstrijd.h>
#include <poolup/resources/msf_reader.h>

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace poolup::game {

class GameCoreStub : public GameCore {
public:
    GameCoreStub();
    ~GameCoreStub() override = default;

    [[nodiscard]] InitResult init(const platform::HostInterfaces& host) override;
    void update(float delta_seconds) override;
    void render() override;
    void handle_input() override;
    [[nodiscard]] GameState state() const override;
    void reset() override;
    void shutdown() override;
    void start_intro() override;

public:
    // Decoded MSF RGBA image.
    struct Bitmap {
        int width = 0;
        int height = 0;
        bool bottom_up = false;
        std::vector<std::uint8_t> rgba;
        // RIW header bytes 14/15 (1, key index): the key colour is transparent
        // (logos 831/832/841/842 use index 0x86). Only the intro draws honour it.
        bool has_key = false;
        std::array<std::uint8_t, 3> key_rgb{};

        [[nodiscard]] bool is_key(const std::uint8_t* px) const {
            return has_key && px[0] == key_rgb[0] && px[1] == key_rgb[1] &&
                   px[2] == key_rgb[2];
        }
        [[nodiscard]] bool valid() const {
            return width > 0 && height > 0 && !rgba.empty();
        }
    };

private:
    // Screens of the original: opening (intro1/intro2/intro5), menu, table,
    // Controls, Hall of Fame and About (credits with intro31/32/41/42).
    // `menu` is screen 0x200a, the plain furniture screen: its +0xa0 hook is
    // 0x410c20 (background 5100, Menu tab, catcher, panel). The port also uses
    // it as the idle menu after Escape; that navigation is port behavior
    // until each screen's key handling is traced (phase 4/5).
    enum class Screen {
        intro,
        menu,
        table,
        controls,
        hall_of_fame,
        about,
        wedstrijd,
    };

    // Screen object the port keeps in the real ScreenManager until each
    // original screen class is ported. It carries the prototype content tag.
    class StubScreen;
    // Supplies the app::AppHost services from the stub (0x40a4a0 side effects).
    class AppHostAdapter;

    [[nodiscard]] Screen screen() const noexcept;
    void show_screen(Screen content);
    [[nodiscard]] static std::uint32_t screen_id(Screen content) noexcept;
    [[nodiscard]] static Screen screen_content(std::uint32_t id) noexcept;
    // 0x42af50 for an app screen request: create or reuse the screen.
    void request_screen(std::uint32_t screen_id);
    [[nodiscard]] std::uint32_t active_screen_tag() const noexcept;

    // Clickable menu panel items (labels are embedded in
    // menuonup/menuoffh; click boxes were measured in these bitmaps).
    enum MenuItem {
        kMenuNewGame = 0,
        kMenuPause,
        kMenuHallOfFame,
        kMenuWedstrijd,
        kMenuControls,
        kMenuOnePlayer,
        kMenuTwoPlayers,
        kMenuSound,
        kMenuMusic,
        kMenuAbout,
        kMenuQuit,
        kMenuItemCount,
    };

    GameState state_;
    const platform::HostInterfaces* host_ = nullptr;
    float accumulator_ = 0.0f;
    bool paused_ = false;
    // App flags and event state of 0x40a4a0: +0xe4 one player, +0xe5 music,
    // +0xe6 effects, cursor hide counter, rank list and pending rank.
    app::AppState app_events_;
    // 0x42af50/0x42b0a0 screen manager; the active screen object carries the
    // prototype content.
    std::unique_ptr<screens::ScreenManager> screens_;

    // --- Intro ------------------------------------------------------------
    int intro_step_ = 0;       // 0 = Intro1, 1 = Intro2, 2 = Intro5
    float intro_timer_ = 0.0f;

    // --- Screen assets ----------------------------------------------------
    Bitmap intro1_;
    Bitmap intro2_;
    Bitmap intro5_;
    Bitmap intro31_;  // "Publisher"
    Bitmap intro32_;  // logo Dommelsch Bier
    Bitmap intro41_;  // "Coding & Design"
    Bitmap intro42_;  //  second credit logo
    Bitmap table_;
    Bitmap menu_background_;
    Bitmap menu_on_up_;
    Bitmap menu_on_hi_;
    Bitmap menu_off_up_;
    Bitmap menu_off_hi_;
    Bitmap menu_tab_;
    Bitmap controls_;
    Bitmap hof_;
    Bitmap menu_about_texture_;
    Bitmap cijfers_;
    Bitmap player1_;
    Bitmap player2_;

    // Messages 130x72 from the original.
    Bitmap msg_ballpock_;
    Bitmap msg_blackbal_;
    Bitmap msg_whitebal_;
    Bitmap msg_pause_;
    Bitmap msg_quit_;
    Bitmap msg_bonus_;
    Bitmap msg_newgame_;
    Bitmap msg_newhighs_;
    Bitmap msg_gameover_;
    Bitmap msg_opposite_;
    Bitmap msg_foul_;

    // Ball renderer (FUN_00401b10 tables, FUN_00401a10 textures 3000..3160)
    // and the RCX palette that maps its indices to RGB.
    BallSpriteTables ball_tables_{};
    bool ball_tables_loaded_ = false;
    std::array<std::vector<std::uint8_t>, 17> ball_textures_{};  // 16 = 3160
    std::vector<std::uint8_t> palette_rgb_;
    // RCX blend tables (palette+0x1c and palette+0x24 in the original).
    std::vector<std::uint8_t> palette_inverse_;
    std::vector<std::uint8_t> palette_weights_;
    // Exact RGB → first palette index, to read the 8 bpp destination back
    // from the RGBA framebuffer.
    std::unordered_map<std::uint32_t, std::uint8_t> palette_index_of_rgb_;

    // Table pieces of the table widget (FUN_0040f4d0): rails and pockets,
    // each with its RAX mask (raw 0..0x3f, same row order as the bitmap).
    struct MaskedBitmap {
        Bitmap bitmap;
        std::vector<std::uint8_t> mask;
        int x = 0;      // screen position
        int y = 0;
        int layer = 0;
    };
    std::vector<MaskedBitmap> table_pieces_;
    MaskedBitmap ball_shadow_{};     // 3310, mask 3311
    MaskedBitmap ball_highlight_{};  // 3300, mask 3301

    // FUN_004100a0: joker/explosion animation (3400 "jexplosi", mask 3410),
    // 7 frames of 55 x 56 stacked bottom-up. Played at layer 0x59 for every
    // event 0x48 (PocketResolved), respot or not.
    MaskedBitmap explosion_sprite_{};
    bool explosion_active_ = false;
    int explosion_x_ = 0;
    int explosion_y_ = 0;
    int explosion_frame_ = 0;
    float explosion_timer_ = 0.0f;

    // FUN_00410630: called-pocket marker ("aim-8-ch" 3800/3801, 20 x 20, no
    // RAX mask — mode 1, color key 0xfd like the ball sprite's mode-1
    // bitmaps). Index 0 = bitmap 3800 (pockets 1..3), index 1 = bitmap 3801
    // (pockets 4..6), matching `(3 < pocket) + 0xed8` in the original.
    std::array<MaskedBitmap, 2> called_pocket_markers_{};

    // Game screen panel (names, counters, messages, pocketed balls) and the
    // MSF bitmaps it shows, by id.
    panel::GamePanel panel_{};
    std::unordered_map<std::uint16_t, MaskedBitmap> panel_bitmaps_;

    // Cursors from the executable's resources (FUN_0042df80) by id.
    CursorTracker cursor_tracker_{};
    // The cue widget holds the mouse capture (0x46aae0) from 0x40ba61.
    bool cue_captured_ = false;
    std::uint16_t bonus_pressed_id_ = 0;  // offer / joker button holding the mouse
    // Mouse routing of the offer buttons and the joker buttons (0x42bbc0..).
    [[nodiscard]] std::uint16_t bonus_button_at(int x, int y) const;
    bool handle_bonus_input(int x, int y, bool down);
    [[nodiscard]] bool bonus_choice_active() const;
    std::unordered_map<std::uint16_t, platform::CursorImage> cursors_;

    // Cue view (FUN_00402050): four quadrant sources, the render cache of
    // FUN_004026f0 and the constants it needs.
    std::array<IndexedBitmap, kCueQuadrants> cue_sources_{};
    bool cue_sources_loaded_ = false;
    Palette16 cue_palette16_{};
    std::uint8_t cue_key_ = 0;
    float cue_diagonal_ = 0.0f;
    CueImage cue_image_{};
    float cue_image_angle_ = -1.0f;  // +0x84, starts at -1.0f
    bool cue_image_valid_ = false;

    // Cue (13x278, newcue5) and aim marker (20x20, aim-8-ch).
    Bitmap cue_;
    Bitmap aim_;

    // App music object +0x58 of 0x40aa2a: it shares the port's single music
    // channel. The track is an RWAV id (6000 mainloop or 6001 introloo).
    std::uint32_t app_music_track_ = 0;
    bool app_music_playing_ = false;
    void play_app_music(std::uint32_t rwav_id);  // 0x418940 + loop + start
    void stop_app_music();                      // release the +0x58 object
    void restart_app_music();                   // 0x418e60 on the object

    // --- Playable slice of the table ------------------------------------------
    physics::Simulator sim_{0};
    rules::Match match_{rules::MatchMode::TwoPlayers, &sim_};
    physics::Random rng_{1};
    rules::MatchMode table_mode_ = rules::MatchMode::TwoPlayers;
    double sim_time_ = 0.0;
    // Shot control of the cue widget (vtable 0x4520ac) and its inputs.
    CueControl cue_control_{};
    double now_ms_ = 0.0;  // GetTickCount stand-in (0x425680)
    bool mouse_was_down_ = false;
    int last_mouse_x_ = -1;
    int last_mouse_y_ = -1;
    bool table_started_ = false;

    // Temporary overlaps (HUD messages) and menu status.
    const Bitmap* message_ = nullptr;
    float message_timer_ = 0.0f;
    bool menu_mouse_down_ = false;

    // Menu screen furniture of 0x410c20 and the panel of 0x413460. The root
    // holds the Menu tab, the catcher and the panel in layer order.
    std::unique_ptr<Widget> menu_root_;
    menu::MenuPanel* menu_panel_ = nullptr;
    bool menu_panel_open_ = false;
    Widget* menu_captured_ = nullptr;  // 0x46aae0 mouse capture

    // Hall of Fame object (0x409c90/0x412270): 8 entries. Loading and
    // saving poolemup.ini is not ported yet.
    highscore::Table high_scores_{};
    // Hall of Fame screen 0x2006 (0x417440/0x417580): bitmap 5110 (hof_) on
    // top of 5100 over 1000, and the text font 5710 + 5711.
    std::vector<std::uint8_t> font_atlas_;  // 5710 indexed rows as stored
    std::vector<std::uint8_t> font_small_atlas_;  // 5709 letterss (name field)
    font::Metrics font_metrics_{};          // 5711
    // Screen fields: +0xb4 selection, +0xb8 previous, +0xc0 count. Entries
    // are revealed one at a time (event 0x5a at construction, then 0x22 from
    // the 0xc8 ms timer 0x1013), so `shown_` is how many are visible.
    int hof_count_ = 0;
    int hof_shown_ = 0;
    std::optional<std::uint32_t> hof_reveal_at_;
    // Number widgets 0x313e+i (4 digits, interval 0x32, count-up on).
    std::array<panel::NumberWidget, highscore::kSlots> hof_numbers_{};
    std::array<bool, highscore::kSlots> hof_number_active_{};
    // Intro screen 0x2007 (docs/reverse-engineering/0x414b80-...).
    struct IntroElement {
        intro::ElementPlan plan;
        intro::ElementTimeline timeline{0};
        intro::Rect rect;          // destination rect (+0x48..), clamped
        intro::Rect source;        // source rect (+0x68..)
        intro::SlideOffsets slide;
        const Bitmap* bitmap = nullptr;
        bool painted = false;
    };
    intro::IntroStateMachine intro_machine_;
    std::vector<IntroElement> intro_elements_;
    std::optional<std::uint32_t> intro_timer_at_;
    int intro_canvas_ = 0;  // 0 black, 802 intro2, 804 intro5
    bool intro_active_ = false;
    bool intro_mouse_down_ = false;
    void intro_advance();  // event 0x22 (0x414c0a)
    void intro_click();    // event 0x12 (0x4152ce)
    void update_intro();
    void render_intro();
    void handle_intro_input();
    void draw_bitmap_region_alpha(const Bitmap& bitmap, int x, int y, int width,
                                  int height, int src_x, int src_y,
                                  std::uint8_t alpha, bool keyed = false);
    void enter_hall_of_fame();
    void reveal_next_hof_entry();  // 0x417c83
    void update_hall_of_fame();
    void draw_text(std::string_view text, int x, int top,
                   const std::vector<std::uint8_t>* atlas = nullptr);
    // Name field of the Hall of Fame (0x418450, created by 0x417580 for the
    // rank that event 8 returns; app +0x204 is set by event 0x63).
    int hof_pending_rank_ = -1;
    int hof_edit_rank_ = -1;  // screen +0xb8
    nameentry::NameEdit hof_edit_;
    [[nodiscard]] bool hof_edit_visible() const;  // shown by 0x417dad
    void handle_hof_text();
    void commit_hof_name();  // event 0x5c, 0x417e91
    void draw_hof_number(const panel::NumberWidget& number, int x, int y);

    // Decoded RWAV effects (PCM 8-bit mono).
    struct Sound {
        std::vector<std::uint8_t> pcm;
        int sample_rate = 22050;
        [[nodiscard]] bool valid() const { return !pcm.empty(); }
    };
    // Game screen sound objects +0x9c, index i = RWAV sound::rwav_id(i).
    std::array<Sound, sound::kSoundCount> sounds_{};
    // Effect channels 1..3 and the host handle playing on each channel.
    sound::EffectChannels channels_{};
    std::array<int, sound::kChannelCount> channel_handles_{-1, -1, -1, -1};
    int music_track_ = sound::kMusicTrack;          // +0xf4
    bool music_playing_ = false;                    // channel 0 busy
    std::optional<std::uint32_t> bonus_refresh_at_{};  // timer of event 0x51
    void start_bonus_round();  // event 0x4f
    void on_diamond_game_over();  // event 0x4a
    std::optional<std::uint32_t> diamond_over_at_{};  // timer of event 0x4e
    bool diamond_banner_ = false;  // widget 0x310c (0x4103a0)
    bool hall_of_fame_requested_ = false;  // event 0x5d, screen 0x2006 not ported
    std::optional<std::uint32_t> bonus_music_at_{};  // timer of event 0x41

    // --- Flow of canvas ---------------------------------------------------
    void start_game(rules::MatchMode mode);
    void after_shot_ended();

    void render_menu();
    void draw_menu_overlay();
    void handle_menu_input();
    // Events delivered by the menu widget tree to the app (0x40a4a0 cases
    // 0x12, 0x1a and 0x15).
    bool handle_app_event(std::uint32_t event, std::uint32_t arg1);
    void activate_menu_item(std::uint16_t item_id);
    void refresh_menu_panel();
    void set_menu_panel_open(bool open);
    [[nodiscard]] const Bitmap* menu_bitmap(std::uint16_t id) const;
    void render_controls();
    void render_wedstrijd();
    void apply_wedstrijd_widgets();  // 0x4142e0 page widgets
    bool on_wedstrijd_button(std::uint16_t id);  // 0x414640
    wedstrijd::Pager wedstrijd_pager_;
    std::unordered_map<std::uint16_t, Bitmap> wedstrijd_bitmaps_;
    void render_hall_of_fame();
    void render_about();

    void start_table();
    void start_new_game();
    void install_match_handlers();
    void update_table(float delta_seconds);
    void handle_table_input();
    void render_table();
    void draw_hud();
    void draw_menu_panel();

    // FUN_004100a0 / FUN_00410630.
    void trigger_explosion(float ball_x, float ball_y);
    void update_explosion(float delta_seconds);
    void load_explosion_assets(const resources::msf::MsfsArchive& archive,
                              std::span<const std::byte> msf);

    // --- Drawing ----------------------------------------------------------
    void draw_bitmap(const Bitmap& bitmap, int x, int y);
    void draw_bitmap_region(const Bitmap& bitmap, int x, int y, int width,
                            int height, int src_x, int src_y,
                            bool keyed = false);
    void draw_digit(int digit, int x, int y);
    void draw_number(int value, int right_x, int y);
    void draw_ball(float x, float y, float radius, std::uint8_t r,
                   std::uint8_t g, std::uint8_t b);
    void draw_ball_sprite(const physics::Ball& ball);
    void load_table_pieces(const resources::msf::MsfsArchive& archive,
                           std::span<const std::byte> msf);
    void draw_masked_bitmap(const MaskedBitmap& piece);
    // Visual rows [first_row, first_row + rows) at (x, y), only screen rows
    // in [clip_top, clip_bottom).
    void draw_masked_part(const MaskedBitmap& piece, int first_row, int rows,
                          int x, int y, int clip_top, int clip_bottom);
    bool load_masked_bitmap(const resources::msf::MsfsArchive& archive,
                            std::span<const std::byte> msf, std::uint16_t id,
                            MaskedBitmap& piece);
    void load_panel_bitmaps(const resources::msf::MsfsArchive& archive,
                            std::span<const std::byte> msf);
    void draw_panel();
    void load_cursors();
    void apply_cursor(std::uint16_t id);
    void update_cursor();
    void load_cue_sprites(const resources::msf::MsfsArchive& archive,
                          std::span<const std::byte> msf);
    void draw_cue();
    void load_ball_sprites(const resources::msf::MsfsArchive& archive,
                           std::span<const std::byte> msf);
    void draw_rect(int x, int y, int w, int h, std::uint8_t r,
                   std::uint8_t g, std::uint8_t b);
    void fill_black();
    void draw_placeholder();

    // --- Messages / HUD ---------------------------------------------------
    void show_message(const Bitmap& message, float seconds);
    void update_message(float delta_seconds);
    void resolve_cue_ball_position();

    // --- Services --------------------------------------------------------
    void play_effect(int event, int argument);
    void start_on_channel(const sound::ChannelPlay& play);
    void stop_channel(int channel);
    void apply_sound_settings();
    void tick_sound(std::uint32_t now);
    void load_sound_by_id(const resources::msf::MsfsArchive& archive,
                          std::span<const std::byte> msf, std::uint16_t id,
                          Sound& out);
    void load_sound(const resources::msf::MsfsArchive& archive,
                    std::span<const std::byte> msf,
                    std::string_view name, Sound& out);
    void save_settings();
    void load_settings();
    void save_high_scores();  // 0x411ae0 -> 0x411fc0
    void load_high_scores();  // 0x411940 -> 0x411b50
    void load_assets();
    void sync_state();
};

} // namespace poolup::game

#endif // POOLUP_GAME_GAME_CORE_STUB_H
