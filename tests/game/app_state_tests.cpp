// App event routing 0x40a4a0 through the ported AppState. The routing tables
// themselves are checked against the executable in poolup_screen_manager; this
// suite checks the recovered effects of each case.

#include <poolup/game/app_state.h>

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << "\n";
    if (!condition) ++failures;
}

using namespace poolup::game::app;

class FakeHost final : public AppHost {
public:
    void open_screen(std::uint32_t screen_id) override {
        calls.push_back("open." + std::to_string(screen_id));
        active_id = screen_id;
    }
    [[nodiscard]] std::uint32_t active_screen_id() const override {
        return active_id;
    }
    [[nodiscard]] std::uint32_t active_screen_tag() const override {
        return active_tag;
    }
    void play_music(std::uint32_t rwav_id) override {
        calls.push_back("play." + std::to_string(rwav_id));
    }
    void restart_music() override { calls.push_back("restart"); }
    void release_music() override { calls.push_back("release"); }
    void stop_all_sound() override { calls.push_back("stop_all"); }
    void apply_game_sound_settings() override { calls.push_back("game_sound"); }
    void reset_sound() override { calls.push_back("reset_sound"); }
    void show_cursor(bool show) override {
        calls.push_back(show ? "cursor.show" : "cursor.hide");
    }
    void set_cursor(std::uint32_t cursor_id) override {
        calls.push_back("cursor." + std::to_string(cursor_id));
    }
    void quit() override { calls.push_back("quit"); }

    std::vector<std::string> calls;
    std::uint32_t active_id = 0;
    std::uint32_t active_tag = 0;
};

bool has(const FakeHost& host, const std::string& call) {
    for (const auto& c : host.calls) {
        if (c == call) return true;
    }
    return false;
}

} // namespace

int main() {
    // --- Screen requests (0x40a4dc, 0x40a512..0x40a5c0) --------------------
    {
        AppState app;
        FakeHost host;
        check(app.dispatch(0x59, 0, 0, host) && has(host, "open.8192"),
              "event 0x59 requests screen 0x2000");
        host.calls.clear();
        check(app.dispatch(0x4e, 0, 0, host) && has(host, "open.8198"),
              "event 0x4e requests screen 0x2006");
        host.calls.clear();
        check(app.dispatch(0x5d, 0, 0, host) && has(host, "open.8198"),
              "event 0x5d requests screen 0x2006");
        host.calls.clear();
        check(app.dispatch(0x5e, 0, 0, host) && has(host, "open.8200"),
              "event 0x5e requests screen 0x2008");
        host.calls.clear();
        check(app.dispatch(0x5f, 0, 0, host) && has(host, "open.8201"),
              "event 0x5f requests screen 0x2009");
        host.calls.clear();
        check(app.dispatch(0x60, 0, 0, host) && has(host, "open.8193"),
              "event 0x60 requests screen 0x2001");
        host.calls.clear();
        check(app.dispatch(0x61, 0, 0, host) && has(host, "open.8202"),
              "event 0x61 requests screen 0x200a");
        host.calls.clear();
        check(!app.dispatch(0x13, 0, 0, host) && host.calls.empty(),
              "unrouted event 0x13 is not handled");
    }

    // --- Panel items (0x40a5ec, byte table 0x40ae18) -----------------------
    {
        AppState app;
        FakeHost host;
        check(app.one_player(), "the app starts with the one-player flag");
        check(app.dispatch(0x15, 0x3152, 0, host) && !app.one_player() &&
                  has(host, "open.8192"),
              "2 Players clears +0xe4 and requests screen 0x2000");
        host.calls.clear();
        check(app.dispatch(0x15, 0x3151, 0, host) && app.one_player() &&
                  has(host, "open.8192"),
              "1 Player sets +0xe4 and requests screen 0x2000");
        host.calls.clear();
        check(app.dispatch(0x15, 0x314c, 0, host) && app.one_player() &&
                  has(host, "open.8192"),
              "New Game sets +0xe4 and requests screen 0x2000");
        host.calls.clear();
        check(!app.dispatch(0x15, 0x3145, 0, host) && host.calls.empty(),
              "item 0x3145 is not routed");
        check(!app.dispatch(0x15, 0x314d, 0, host) && host.calls.empty(),
              "item 0x314d (Pause) is not routed by 0x40a4a0");
        check(!app.dispatch(0x15, 0x3157, 0, host) && host.calls.empty(),
              "item 0x3157 is outside the switch range");

        host.calls.clear();
        host.active_tag = 0x7350;
        check(app.dispatch(0x15, 0x314e, 0, host) && host.calls.empty(),
              "Hall of Fame item is skipped while tag 0x7350 is active");
        host.active_tag = 0x1234;
        check(app.dispatch(0x15, 0x314e, 0, host) && has(host, "open.8198"),
              "Hall of Fame item requests screen 0x2006 otherwise");

        host.calls.clear();
        host.active_tag = 0x6372;
        check(app.dispatch(0x15, 0x3155, 0, host) && host.calls.empty(),
              "About item is skipped while tag 0x6372 is active");
        host.active_tag = 0;
        check(app.dispatch(0x15, 0x3155, 0, host) && has(host, "open.8193"),
              "About item requests screen 0x2001 otherwise");

        host.calls.clear();
        host.active_tag = 0x7550;
        check(app.dispatch(0x15, 0x3144, 0, host) && host.calls.empty(),
              "item 0x3144 is skipped while tag 0x7550 is active");
        host.active_tag = 0;
        check(app.dispatch(0x15, 0x3144, 0, host) && has(host, "open.8202"),
              "item 0x3144 requests screen 0x200a otherwise");

        host.calls.clear();
        check(app.dispatch(0x15, 0x3156, 0, host) && has(host, "quit"),
              "Quit item calls application vtable +0x9c");
    }

    // --- Music (0x40aa2a, 0x40aa8d, 0x40a759) -------------------------------
    {
        AppState app;
        FakeHost host;
        check(app.dispatch(0x58, 0x2007, 0, host) && has(host, "play.6001"),
              "event 0x58 on the intro plays 6001 introloo");
        host.calls.clear();
        check(app.dispatch(0x58, 0x2006, 0, host) && host.calls.empty(),
              "event 0x58 does nothing while a music object exists");

        // The music object still exists while the setting toggles.
        host.calls.clear();
        check(app.dispatch(0x15, 0x3154, 0, host) && !app.music_enabled(),
              "Music item toggles +0xe5");
        check(has(host, "stop_all"),
              "toggling music off stops all sound");
        host.calls.clear();
        check(app.dispatch(0x15, 0x3154, 0, host) && app.music_enabled(),
              "Music item toggles back on");
        check(has(host, "restart"),
              "toggling music on restarts the playing music object");

        host.calls.clear();
        check(app.dispatch(0x15, 0x3153, 0, host) && !app.effects_enabled(),
              "Effects item toggles +0xe6");
        check(!has(host, "restart"),
              "effects toggle does not restart the music");

        host.calls.clear();
        host.active_id = 0x2000;
        check(app.dispatch(0x15, 0x3154, 0, host) &&
                  has(host, "game_sound"),
              "on the game screen the toggle refreshes its sound (0x409330)");
        host.active_id = 0;

        app.set_music_enabled(true);  // the game-screen toggle above turned it off
        host.calls.clear();
        check(app.dispatch(0x50, 0x1770, 0, host) && has(host, "release") &&
                  has(host, "play.6000"),
              "event 0x50 releases the old music and plays the requested track");
        host.calls.clear();
        app.set_music_enabled(false);
        check(app.dispatch(0x50, 0x1770, 0, host) && has(host, "release") &&
                  !has(host, "play.6000"),
              "event 0x50 does not play while music is disabled");
        app.set_music_enabled(true);
    }

    // --- Cursor counter (0x40abcf / 0x40ab9a) ------------------------------
    {
        AppState app;
        FakeHost host;
        check(app.dispatch(0x56, 0, 0, host) &&
                  app.cursor_hide_count() == 1 && has(host, "cursor.hide"),
              "event 0x56 hides the cursor at count 0");
        host.calls.clear();
        check(app.dispatch(0x56, 0, 0, host) &&
                  app.cursor_hide_count() == 2 && host.calls.empty(),
              "a second 0x56 only increments the counter");
        check(app.dispatch(0x57, 0, 0, host) &&
                  app.cursor_hide_count() == 1 && host.calls.empty(),
              "0x57 decrements without showing at 1");
        check(app.dispatch(0x57, 0, 0, host) &&
                  app.cursor_hide_count() == 0 && has(host, "cursor.show") &&
                  has(host, "cursor.0"),
              "0x57 at zero shows the cursor and selects cursor 0");
    }

    // --- Rank list and stored arguments (0x40a9ad .. 0x40ab7d) -------------
    {
        AppState app;
        FakeHost host;
        check(app.dispatch(0x62, 3, 0, host) && app.rank_count() == 1 &&
                  app.rank(0) == 3,
              "event 0x62 appends a rank");
        check(app.dispatch(0x62, 1, 0, host) && app.rank(0) == 4 &&
                  app.rank(1) == 1,
              "a lower rank appends and shifts existing ranks up");
        check(app.dispatch(0x62, 5, 0, host) && app.rank(2) == 5,
              "a higher rank appends unchanged");
        check(app.dispatch(0x63, 7, 0, host) && app.pending_rank() == 7,
              "event 0x63 stores the pending rank");
        check(app.dispatch(0x5b, 0, 0, host) && app.rank_count() == 0,
              "event 0x5b clears the rank list");
        check(app.dispatch(0x65, 9, 0, host) && app.stored_68() == 9,
              "event 0x65 stores app +0x68");
        check(app.dispatch(0x66, 11, 0, host) && app.stored_6c() == 11,
              "event 0x66 stores app +0x6c");
    }

    // --- Sound reset (0x40ab14) -------------------------------------------
    {
        AppState app;
        FakeHost host;
        check(app.dispatch(0x64, 0, 0, host) && has(host, "stop_all") &&
                  has(host, "release") && has(host, "reset_sound"),
              "event 0x64 stops sound, releases music and resets the system");
    }

    return failures == 0 ? 0 : 1;
}
