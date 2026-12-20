#include <poolup/game/high_score.h>
#include <poolup/game_core.h>
#include <poolup/platform.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    if (condition) {
        std::cout << "PASS: " << message << "\n";
    } else {
        std::cout << "FAIL: " << message << "\n";
        ++failures;
    }
}

uint32_t fnv1a(std::span<const std::uint8_t> bytes) {
    uint32_t h = 0x811c9dc5u;
    for (std::uint8_t b : bytes) {
        h ^= b;
        h *= 0x01000193u;
    }
    return h;
}

std::vector<std::uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    in.seekg(0, std::ios::end);
    const auto size = static_cast<std::streamsize>(in.tellg());
    in.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> data(static_cast<size_t>(size));
    if (size > 0) {
        in.read(reinterpret_cast<char*>(data.data()), size);
    }
    return data;
}

class MemoryFramebuffer : public poolup::platform::Framebuffer {
public:
    MemoryFramebuffer(int w, int h)
        : w_(w), h_(h), pixels_(static_cast<size_t>(w) * h * 4, 0) {}

    [[nodiscard]] int width() const override { return w_; }
    [[nodiscard]] int height() const override { return h_; }
    [[nodiscard]] std::uint8_t* pixels() override { return pixels_.data(); }
    [[nodiscard]] const std::uint8_t* pixels() const override {
        return pixels_.data();
    }
    [[nodiscard]] size_t row_bytes() const override {
        return static_cast<size_t>(w_) * 4;
    }
    void present() override {}

private:
    int w_;
    int h_;
    std::vector<std::uint8_t> pixels_;
};

class TestInput : public poolup::platform::Input {
public:
    void press(Key key) {
        pressed_[static_cast<size_t>(key)] = true;
    }
    void clear() { pressed_.fill(false); }
    void move_mouse(int x, int y) {
        mouse_x_ = x;
        mouse_y_ = y;
    }
    void set_mouse(bool down) { mouse_down_ = down; }

    [[nodiscard]] bool key_pressed(Key key) const override {
        return pressed_[static_cast<size_t>(key)];
    }
    [[nodiscard]] bool key_released(Key) const override { return false; }
    [[nodiscard]] bool key_held(Key) const override { return false; }
    [[nodiscard]] int mouse_x() const override { return mouse_x_; }
    [[nodiscard]] int mouse_y() const override { return mouse_y_; }
    [[nodiscard]] int mouse_dx() const override { return 0; }
    [[nodiscard]] int mouse_dy() const override { return 0; }
    [[nodiscard]] bool mouse_button_pressed(int) const override {
        return mouse_down_;
    }
    bool poll() override { return true; }

private:
    std::array<bool, static_cast<size_t>(Key::count)> pressed_{};
    int mouse_x_ = 0;
    int mouse_y_ = 0;
    bool mouse_down_ = false;
};

class NullAudio : public poolup::platform::Audio {
public:
    int play_sound(std::span<const std::uint8_t>, int) override { return -1; }
    void stop_sound(int) override {}
    bool play_music(std::span<const std::uint8_t> pcm, int, bool) override {
        last_music_size = pcm.size();
        ++music_starts;
        music_on = true;
        return true;
    }
    void stop_music() override { music_on = false; }
    int music_starts = 0;
    std::size_t last_music_size = 0;
    bool music_on = false;
    void set_music_volume(float v) override { music_volume = v; }
    void set_sfx_volume(float v) override { sfx_volume = v; }
    void set_master_volume(float v) override { master_volume = v; }
    void update() override {}

    float music_volume = 1.0f;
    float sfx_volume = 1.0f;
    float master_volume = 1.0f;
};

class NullClock : public poolup::platform::Clock {
public:
    [[nodiscard]] float delta_time() override { return 0.0f; }
    [[nodiscard]] uint64_t now_ms() override { return 0; }
};

class TestStorage : public poolup::platform::Storage {
public:
    explicit TestStorage(std::vector<std::uint8_t> msf) : msf_(std::move(msf)) {}

    [[nodiscard]] std::vector<std::uint8_t> read(std::string_view key) override {
        if (key == "game/PoolEmUp.MSF") return msf_;
        const auto it = data_.find(std::string(key));
        return it == data_.end() ? std::vector<std::uint8_t>{} : it->second;
    }
    void write(std::string_view key, std::span<const std::uint8_t> data) override {
        data_[std::string(key)] =
            std::vector<std::uint8_t>(data.begin(), data.end());
    }
    [[nodiscard]] bool exists(std::string_view key) override {
        if (key == "game/PoolEmUp.MSF") return !msf_.empty();
        return data_.contains(std::string(key));
    }
    void remove(std::string_view key) override { data_.erase(std::string(key)); }

    void set(std::string_view key, std::string_view text) {
        data_[std::string(key)] =
            std::vector<std::uint8_t>(text.begin(), text.end());
    }
    [[nodiscard]] std::string get(std::string_view key) const {
        const auto it = data_.find(std::string(key));
        return it == data_.end()
                   ? std::string{}
                   : std::string(it->second.begin(), it->second.end());
    }

private:
    std::vector<std::uint8_t> msf_;
    std::map<std::string, std::vector<std::uint8_t>, std::less<>> data_;
};

class TestLogger : public poolup::platform::Logger {
public:
    void log(std::string_view) override {}
    void warn(std::string_view) override {}
    void error(std::string_view) override {}
};

std::filesystem::path find_msf() {
    if (const char* env = std::getenv("POOLUP_MSF")) {
        std::filesystem::path p(env);
        if (std::filesystem::exists(p)) return p;
    }
    return std::filesystem::path(POOLUP_SOURCE_DIR) / "Pool 'm Up" / "Media" /
           "PoolEmUp.MSF";
}

uint32_t framebuffer_hash(const MemoryFramebuffer& fb) {
    return fnv1a(std::span<const std::uint8_t>(fb.pixels(),
                                               static_cast<size_t>(fb.width()) *
                                                   fb.height() * 4u));
}

} // namespace

int main() {
    const auto msf_path = find_msf();
    if (!std::filesystem::exists(msf_path)) {
        std::cout << " SKIP: Original MSF not found in " << msf_path << ".\n";
        return 0;
    }

    const auto msf = read_file(msf_path);
    check(!msf.empty(), "actual read MSF from disk");

    // --- Menu and table with the real MSF --------------------------------------
    {
        auto framebuffer = std::make_unique<MemoryFramebuffer>(640, 480);
        auto* fb = framebuffer.get();

        auto input = std::make_unique<TestInput>();
        auto* input_ptr = input.get();

        auto audio = std::make_unique<NullAudio>();
        auto* audio_ptr = audio.get();

        poolup::platform::HostInterfaces host;
        host.framebuffer = std::move(framebuffer);
        host.input = std::move(input);
        host.audio = std::move(audio);
        host.clock = std::make_unique<NullClock>();
        auto storage = std::make_unique<TestStorage>(msf);
        auto* storage_ptr = storage.get();
        // One verified Hall of Fame entry, so the screen also draws a name and
        // a score through the font (0x431840) and the digit sheet.
        storage->set(
            poolup::game::highscore::kIniStorageKey,
            "Count=2\nName0=Player\nScore0=1000\nDommelsch0=1\nCode0=" +
                poolup::game::highscore::make_code("Player", 1000, 1) +
                "\nName1=Rival\nScore1=500\nDommelsch1=1\nCode1=" +
                poolup::game::highscore::make_code("Rival", 500, 1) + "\n");
        host.storage = std::move(storage);
        host.logger = std::make_unique<TestLogger>();

        auto game = poolup::game::create_game_core();
        const auto init = game->init(host);
        check(init.success, " nucleus initializes with real MSF");

        // Confirmed against the original executable: launch goes straight
        // into a 1-player table, not the menu screen (game_core_stub.cpp
        // init()). Escape (0x40a4a0's screen 0x2000 -> idle transition,
        // recovered key) returns to the idle menu furniture of 0x410c20
        // this block exercises: background 5100 (menu8grn) and the Menu
        // tab 5000 at (0, 0x1cd), panel 0x311d and catcher 0x3118 hidden.
        input_ptr->press(poolup::platform::Input::Key::esc);
        game->handle_input();
        input_ptr->clear();

        game->render();
        {
            const auto hash = framebuffer_hash(*fb);
            char text[16];
            std::snprintf(text, sizeof(text), "%08x", hash);
            check(hash == 0x2e0f2c99u,
                  std::string("composite menu checks (background + Menu tab), hash ") +
                      text);
        }
        check(fb->pixels()[0] == 255 && fb->pixels()[1] == 255 &&
                  fb->pixels()[2] == 247 && fb->pixels()[3] == 255,
              " first pixel of the menu check");

        const auto click = [&](int x, int y) {
            input_ptr->move_mouse(x, y);
            input_ptr->set_mouse(true);
            game->handle_input();
            input_ptr->set_mouse(false);
            game->handle_input();
        };

        // Event 0x12 with id 0x311c: the Menu tab opens panel 0x311d.
        click(10, 470);
        game->render();
        {
            const auto hash = framebuffer_hash(*fb);
            char text[16];
            std::snprintf(text, sizeof(text), "%08x", hash);
            check(hash == 0xf3fbcc24u,
                  std::string("open menu panel 0x311d, hash ") + text);
        }

        // Item 0x3153 (Soundeffects) at y 0x6e + 213. A change runs
        // FUN_00409330: the playing loop is not restarted when only the
        // effects change.
        const int starts = audio_ptr->music_starts;
        click(10, 330);
        input_ptr->clear();
        check(audio_ptr->music_starts == starts,
              "Soundeffects item toggles effects without restarting the music");

        // Item 0x3154 (Music) at y 0x6e + 233. Music off stops channel 0.
        click(10, 360);
        input_ptr->clear();
        check(!audio_ptr->music_on, "Music item stops the music");
        {
            // 0x40a2a0 writes SoundTrack/SoundEffects back to [Settings].
            const auto settings = poolup::ini::parse(
                storage_ptr->get("poolemup.ini/Settings"));
            check(settings.at("SoundEffects") == "0" &&
                      settings.at("SoundTrack") == "0",
                  " sound settings are saved to [Settings] (0x40a2a0)");
        }

        // Item 0x314e (Hall of Fame) at y 0x6e + 66..89 opens screen 0x2006
        // (0x417440/0x417580). The panel stays open over it.
        game->render();
        const auto menu_before_hof = framebuffer_hash(*fb);
        click(10, 0x6e + 75);
        input_ptr->clear();
        game->render();
        const auto first_entry_hash = framebuffer_hash(*fb);
        {
            const auto hash = first_entry_hash;
            char text[16];
            std::snprintf(text, sizeof(text), "%08x", hash);
            check(hash != menu_before_hof,
                  std::string("Hall of Fame item shows screen 0x2006, hash ") +
                      text);
        }
        // One entry is revealed per 0xc8 ms timer tick (events 0x5a/0x22).
        game->update(0.2f);
        game->render();
        const auto second_entry_hash = framebuffer_hash(*fb);
        check(second_entry_hash != first_entry_hash,
              " the second entry appears after 200 ms");
        // Let the number count-up and its digit bounce settle (the bounce
        // advances once per 0x32 ms tick until it wraps to 0).
        for (int i = 0; i < 12; ++i) game->update(0.2f);
        game->render();
        const auto settled_hash = framebuffer_hash(*fb);
        game->update(0.2f);
        game->render();
        check(framebuffer_hash(*fb) == settled_hash,
              " no further change once every entry is shown");
        // Escape leaves the screen (the back button 0x3145 is not ported).
        input_ptr->press(poolup::platform::Input::Key::esc);
        game->handle_input();
        input_ptr->clear();
        game->render();
        check(fb->pixels()[0] == 255 && fb->pixels()[1] == 255 &&
                  fb->pixels()[2] == 247,
              " Escape returns from the Hall of Fame to the menu");

        // Item 0x3155 (About) at y 0x6e + 275..300 opens screen 0x2001
        // (0x40d110). 0x40a806 skips the request when the About tag 0x6372 is
        // already active; here it switches from the idle menu.
        game->render();
        const auto menu_before_about = framebuffer_hash(*fb);
        click(10, 0x6e + 285);
        input_ptr->clear();
        game->render();
        const auto about_hash = framebuffer_hash(*fb);
        check(about_hash != menu_before_about,
              "About item shows screen 0x2001");
        // Escape is port behavior (0x410aa0 handles no keys). Close the panel
        // first: the About item stays highlighted, so an open panel would not
        // return to the same frame. With the panel closed the menu frame must
        // equal the one captured at the top of this block.
        click(10, 470);  // Menu tab toggles the panel closed (event 0x12)
        input_ptr->press(poolup::platform::Input::Key::esc);
        game->handle_input();
        input_ptr->clear();
        game->render();
        {
            const auto hash = framebuffer_hash(*fb);
            char text[16];
            std::snprintf(text, sizeof(text), "%08x", hash);
            check(hash == 0x2e0f2c99u,
                  std::string(" Escape returns from About to the menu frame, hash ") +
                      text);
        }
        click(10, 470);  // reopen the panel for the next item

        // Item 0x3150 (Controls) at y 0x6e + 110..152 opens screen 0x2009
        // (0x410880). Same pattern: check the frame changes, then close the
        // panel and Escape back to the known menu frame.
        click(10, 0x6e + 120);
        input_ptr->clear();
        game->render();
        check(framebuffer_hash(*fb) != 0x2e0f2c99u,
              "Controls item shows screen 0x2009");
        click(10, 470);  // close the panel
        input_ptr->press(poolup::platform::Input::Key::esc);
        game->handle_input();
        input_ptr->clear();
        game->render();
        check(framebuffer_hash(*fb) == 0x2e0f2c99u,
              " Escape returns from Controls to the menu frame");
        click(10, 470);  // reopen the panel for the next item

        // Item 0x314f (Wedstrijd) at y 0x6e + 89..110 opens screen 0x2008
        // (0x4142e0). Buttons 0x311b (next, at 0x1ef,0x13c) and 0x3122
        // (previous, at 0x1da,0x13c) move the page (0x414640).
        click(10, 0x6e + 95);
        input_ptr->clear();
        click(10, 470);  // close the panel
        // Rows above the buttons only: the port does not track hover leave, so a
        // clicked button keeps its highlight bitmap (0x42bf30).
        const auto region_hash = [&] {
            return fnv1a(std::span<const std::uint8_t>(fb->pixels(), static_cast<size_t>(fb->row_bytes()) * 300u));
        };
        const auto park = [&] {
            input_ptr->move_mouse(320, 20);
            game->handle_input();
        };
        park();
        game->render();
        const auto wedstrijd_page0 = region_hash();
        check(wedstrijd_page0 != 0x2e0f2c99u, "Wedstrijd item shows screen 0x2008");
        click(0x1ef + 5, 0x13c + 5);
        park();
        game->render();
        const auto wedstrijd_page1 = region_hash();
        check(wedstrijd_page1 != wedstrijd_page0, " button 0x311b shows page 1");
        click(0x1ef + 5, 0x13c + 5);
        park();
        game->render();
        const auto wedstrijd_page2 = region_hash();
        check(wedstrijd_page2 != wedstrijd_page1 && wedstrijd_page2 != wedstrijd_page0,
              " button 0x311b shows page 2");
        click(0x1ef + 5, 0x13c + 5);
        park();
        game->render();
        const auto wedstrijd_page3 = region_hash();
        check(wedstrijd_page3 != wedstrijd_page2, " button 0x311b shows page 3");
        click(0x1ef + 5, 0x13c + 5);
        park();
        game->render();
        check(region_hash() == wedstrijd_page3, " page 3 is the last page");
        click(0x1da + 5, 0x13c + 5);
        park();
        game->render();
        check(region_hash() == wedstrijd_page2, " button 0x3122 goes back to page 2");
        click(0x1da + 5, 0x13c + 5);
        click(0x1da + 5, 0x13c + 5);
        park();
        game->render();
        check(region_hash() == wedstrijd_page0, " page 0 shows no instruction page");
        input_ptr->press(poolup::platform::Input::Key::esc);
        game->handle_input();
        input_ptr->clear();
        game->render();
        check(framebuffer_hash(*fb) == 0x2e0f2c99u,
              " Escape returns from Wedstrijd to the menu frame");
        click(10, 470);  // reopen the panel for the next item

        // Item 0x3152 (2 Players) at y 0x6e + 170..213 starts the game
        // screen with two players (0x40a4a0).
        click(10, 300);
        input_ptr->clear();
        check(game->state().players == 2, " 2 Players item selects two players");

        game->render();
        {
            const auto hash = framebuffer_hash(*fb);
            char text[16];
            std::snprintf(text, sizeof(text), "%08x", hash);
            // Prototype frame, not an original capture. The hash moved
            // when init() started tracking rebuild the 1-player table
            // the port now auto-starts (see init()): this is the second
            // start_table() of the run (after the initial one-player
            // table and the Escape back to the menu above), not the
            // first, though new_rack() reseeds rng_ to 1 either way.
            check(hash == 0xb3461f4eu,
                  std::string("real table with rails, pockets and balls, hash ") +
                      text);
        }
        check(fb->pixels()[0] == 66 && fb->pixels()[1] == 8 &&
                  fb->pixels()[2] == 0 && fb->pixels()[3] == 255,
              " first table pixel checks out");

        // Pause (item "Pause game - P") freezes the advance of time.
        input_ptr->press(poolup::platform::Input::Key::p);
        game->handle_input();
        input_ptr->clear();
        const auto frame_before = game->state().frame;
        game->update(0.5f);
        check(game->state().frame == frame_before,
              " pause freezes game update");

        game->shutdown();
    }

    // --- High scores through Storage (0x411940 loads, 0x411ae0 saves) ---------
    {
        namespace hs = poolup::game::highscore;
        auto storage = std::make_unique<TestStorage>(msf);
        auto* storage_ptr = storage.get();
        const std::string code = hs::make_code("Player", 1000, 1);
        storage_ptr->set(hs::kIniStorageKey,
                         "Count=1\nName0=Player\nScore0=1000\n"
                         "Dommelsch0=1\nCode0=" + code + "\n");

        auto framebuffer = std::make_unique<MemoryFramebuffer>(640, 480);
        poolup::platform::HostInterfaces host;
        host.framebuffer = std::move(framebuffer);
        host.input = std::make_unique<TestInput>();
        host.audio = std::make_unique<NullAudio>();
        host.clock = std::make_unique<NullClock>();
        host.storage = std::move(storage);
        host.logger = std::make_unique<TestLogger>();

        auto game = poolup::game::create_game_core();
        check(game->init(host).success, " nucleus initializes for high scores");
        game->shutdown();
        const auto section = poolup::ini::parse(storage_ptr->get(hs::kIniStorageKey));
        const auto count = section.find("Count");
        const auto name = section.find("Name0");
        const auto score = section.find("Score0");
        check(count != section.end() && count->second == "1" &&
                  name != section.end() && name->second == "Player" &&
                  score != section.end() && score->second == "1000",
              " a verified high score is loaded at init and saved at shutdown");
    }
    {
        namespace hs = poolup::game::highscore;
        auto storage = std::make_unique<TestStorage>(msf);
        auto* storage_ptr = storage.get();
        storage_ptr->set(hs::kIniStorageKey,
                         "Count=1\nName0=Cheater\nScore0=99999\n"
                         "Dommelsch0=1\nCode0=AAAAAAAAAAAAAAAA\n");

        auto framebuffer = std::make_unique<MemoryFramebuffer>(640, 480);
        poolup::platform::HostInterfaces host;
        host.framebuffer = std::move(framebuffer);
        host.input = std::make_unique<TestInput>();
        host.audio = std::make_unique<NullAudio>();
        host.clock = std::make_unique<NullClock>();
        host.storage = std::move(storage);
        host.logger = std::make_unique<TestLogger>();

        auto game = poolup::game::create_game_core();
        check(game->init(host).success, " nucleus initializes for a bad code");
        game->shutdown();
        const auto section = poolup::ini::parse(storage_ptr->get(hs::kIniStorageKey));
        check(section.at("Count") == "0",
              " a high score with a wrong code is dropped (0x411b50)");
    }

    // --- Intro screen 0x2007 (state machine + elements, docs 0x414b80) --------
    {
        auto framebuffer = std::make_unique<MemoryFramebuffer>(640, 480);
        auto* fb = framebuffer.get();
        auto input = std::make_unique<TestInput>();
        auto* input_ptr = input.get();

        poolup::platform::HostInterfaces host;
        host.framebuffer = std::move(framebuffer);
        host.input = std::move(input);
        auto intro_audio = std::make_unique<NullAudio>();
        auto* intro_audio_ptr = intro_audio.get();
        host.audio = std::move(intro_audio);
        host.clock = std::make_unique<NullClock>();
        host.storage = std::make_unique<TestStorage>(msf);
        host.logger = std::make_unique<TestLogger>();

        auto game = poolup::game::create_game_core();
        check(game->init(host).success, " nucleus initializes for the intro");
        const auto game_track_size = intro_audio_ptr->last_music_size;
        game->start_intro();
        // 0x40aa2a: the intro plays 6001 introloo, not the game track.
        check(intro_audio_ptr->music_on && intro_audio_ptr->last_music_size != 0 &&
                  intro_audio_ptr->last_music_size != game_track_size,
              " the intro plays its own looping music (6001 introloo)");

        const auto lit = [&](int x0, int y0, int x1, int y1) {
            int count = 0;
            for (int y = y0; y < y1; ++y) {
                for (int x = x0; x < x1; ++x) {
                    const std::uint8_t* p =
                        fb->pixels() + static_cast<size_t>(y) * fb->row_bytes() +
                        static_cast<size_t>(x) * 4;
                    if (p[0] != 0 || p[1] != 0 || p[2] != 0) ++count;
                }
            }
            return count;
        };

        // The widget starts as a black canvas (0x4148f0).
        game->render();
        check(lit(0, 0, 640, 480) == 0, " intro starts on a black canvas");

        // 700 ms: the 0x1004 slide (500 ms) of rect (248,0)-(388,94) is done,
        // and nothing else is drawn yet (0x1005 is a 1500 ms delay).
        for (int i = 0; i < 14; ++i) game->update(0.05f);
        game->render();
        check(lit(248, 0, 388, 94) > 0, " the slide piece is drawn inside its rect");
        check(lit(0, 100, 640, 480) == 0 && lit(388, 0, 640, 94) == 0,
              " nothing is drawn outside the slide rect");

        // Clicks (mouse up on widget 0x3001, 0x4152ce) advance one state each.
        const auto click = [&] {
            input_ptr->set_mouse(true);
            game->handle_input();
            input_ptr->set_mouse(false);
            game->handle_input();
            game->update(0.0f);
        };
        // From 0x1005 to 0x100a takes five clicks: the full-screen intro2.
        for (int i = 0; i < 5; ++i) click();
        game->render();
        check(lit(0, 0, 640, 480) > 100000, " state 0x100a shows the intro2 canvas");
        const std::uint32_t intro2_hash = framebuffer_hash(*fb);
        // 0x100b, 0x100d, 0x100e (its 0 ms timer enters 0x100f on the next
        // update), 0x1011, 0x1012: five clicks.
        for (int i = 0; i < 5; ++i) click();
        game->render();
        check(framebuffer_hash(*fb) != intro2_hash && lit(0, 0, 640, 480) > 100000,
              " state 0x1012 shows the intro5 canvas");
        const std::uint32_t intro5_hash = framebuffer_hash(*fb);
        click();  // 0x1013: event 0x59 opens the game screen
        game->update(0.0f);
        game->render();
        game->update(0.1f);
        game->render();
        check(framebuffer_hash(*fb) != intro5_hash,
              " the end of the intro opens the game screen");
        // The game screen takes the music channel back (0x408332) with its own
        // track after the intro loop.
        check(intro_audio_ptr->music_on &&
                  intro_audio_ptr->last_music_size == game_track_size,
              " the game music plays after the intro");
        game->shutdown();
    }

    // --- Fallback without an MSF ----------------------------------------------
    {
        auto framebuffer = std::make_unique<MemoryFramebuffer>(640, 480);
        auto* fb = framebuffer.get();

        poolup::platform::HostInterfaces host;
        host.framebuffer = std::move(framebuffer);
        host.input = std::make_unique<TestInput>();
        host.audio = std::make_unique<NullAudio>();
        host.clock = std::make_unique<NullClock>();
        host.storage = std::make_unique<TestStorage>(std::vector<std::uint8_t>{});
        host.logger = std::make_unique<TestLogger>();

        auto game = poolup::game::create_game_core();
        const auto init = game->init(host);
        check(init.success, " nucleus boot without MSF (placeholder)");

        game->render();
        check(fb->pixels()[0] == 20 && fb->pixels()[1] == 80 &&
                  fb->pixels()[2] == 40 && fb->pixels()[3] == 255,
              " placeholder is drawn when MSF is missing");

        game->shutdown();
    }

    if (failures == 0) {
        std::cout << "\nAll core tests passed.\n";
        return 0;
    }
    std::cout << "\n" << failures << " test(s) failed.\n";
    return 1;
}
