#include <poolup/game/app_events.h>
#include <poolup/game/screen_catalog.h>
#include <poolup/game/screen_manager.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << "\n";
    if (!condition) ++failures;
}

using namespace poolup::game::screens;

std::vector<std::uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(in)),
                                    std::istreambuf_iterator<char>());
}

std::uint32_t read_u32(const std::vector<std::uint8_t>& data, std::size_t at) {
    if (at + 4 > data.size()) return 0xffffffffu;
    return static_cast<std::uint32_t>(data[at]) |
           (static_cast<std::uint32_t>(data[at + 1]) << 8) |
           (static_cast<std::uint32_t>(data[at + 2]) << 16) |
           (static_cast<std::uint32_t>(data[at + 3]) << 24);
}

// .rdata/.data/.text map at file offset = VA - 0x400000 in this PE.
std::size_t file_offset(std::uint32_t va) {
    return static_cast<std::size_t>(va - 0x400000u);
}

// First `call rel32` inside [start, start + limit) whose target is `target`.
bool calls_within(const std::vector<std::uint8_t>& exe, std::uint32_t start,
                  std::uint32_t limit, std::uint32_t target) {
    for (std::uint32_t i = 0; i < limit; ++i) {
        const std::size_t at = file_offset(start + i);
        if (at >= exe.size()) return false;
        if (exe[at] != 0xE8) continue;
        const std::uint32_t rel = read_u32(exe, at + 1);
        if (start + i + 5 + rel == target) return true;
    }
    return false;
}

class FakeScreen final : public ScreenObject {
public:
    FakeScreen(ScreenId id, std::vector<std::string>& calls)
        : ScreenObject(id), calls_(calls) {}

    bool invalidation_needed() const noexcept override { return true; }
    void prepare_to_leave() override { calls_.push_back("old.prepare"); }
    void activate() override { calls_.push_back("target.activate"); }
    void set_visible(bool visible, int) override {
        calls_.push_back(visible ? "target.show" : "target.hide");
    }
    void invalidate() override { calls_.push_back("target.invalidate"); }
    void paint() override { calls_.push_back("target.paint"); }
    void cleanup_before_destroy() override { calls_.push_back("old.cleanup"); }
    void destroy_slot() override { calls_.push_back("old.destroy"); }
    void release_components() override { calls_.push_back("old.release"); }

private:
    std::vector<std::string>& calls_;
};

// Screen that keeps the generic 0x409e40 activation.
class ActivatingScreen final : public ScreenObject {
public:
    ActivatingScreen(ScreenId id, std::vector<std::string>& calls)
        : ScreenObject(id), calls_(calls) {}

    bool invalidation_needed() const noexcept override { return false; }
    void prepare_to_leave() override {}
    void set_visible(bool, int) override {}
    void invalidate() override {}
    void paint() override {}
    void cleanup_before_destroy() override {}
    void destroy_slot() override {}
    void release_components() override {}
    void first_activation() override {
        calls_.push_back(activating_screen() == this ? "hook.self" : "hook.other");
    }

private:
    std::vector<std::string>& calls_;
};

} // namespace

int main() {
    // --- Screen target catalog (0x42ff90 initializers) ---------------------
    const std::filesystem::path root = POOLUP_SOURCE_DIR;
    const auto exe = read_file(root / "Pool 'm Up" / "Pool 'm Up.exe");
    if (exe.size() > 0x528a4) {
        bool records = true;
        for (const ScreenClass& entry : kScreenClasses) {
            const std::size_t init = file_offset(entry.initializer_va);
            const bool size32 = exe[init - 5] == 0x68 &&
                                read_u32(exe, init - 4) == entry.object_size;
            const bool size8 = exe[init - 2] == 0x6A &&
                               exe[init - 1] == entry.object_size;
            records = records && exe[init] == 0x68 &&
                      read_u32(exe, init + 1) == entry.tag &&
                      exe[init + 5] == 0xB9 &&
                      read_u32(exe, init + 6) == entry.descriptor_va &&
                      (size32 || size8) &&
                      calls_within(exe, entry.create_va, 0x100,
                                   entry.constructor_va);
            if (entry.screen_tag != 0) {
                records = records &&
                          read_u32(exe, file_offset(entry.screen_tag_va)) ==
                              entry.screen_tag;
            }
        }
        check(records,
              "every screen class matches its 0x42ff90 initializer: tag, "
              "descriptor, size and constructor");

        check(screen_class_for_id(0x2000) == &kScreenClasses[0] &&
                  screen_class_for_id(0x2007) == &kScreenClasses[3] &&
                  screen_class_for_id(0x1234) == nullptr &&
                  screen_class_for_id(0) == nullptr,
              "screen ids resolve to their class entries (0x40a4a0 requests)");
        check(screen_class_for_tag(0x800) == &kScreenClasses[0] &&
                  screen_class_for_tag(0x803) == &kScreenClasses[3] &&
                  screen_class_for_tag(0x807) == &kScreenClasses[7] &&
                  screen_class_for_tag(0x7ff) == nullptr,
              "class keys resolve to their entries (0x4302b0 lookup)");
    } else {
        std::cout << "SKIP: original executable not found\n";
    }

    // --- App event routing (0x40a4a0 tables) -------------------------------
    if (exe.size() > 0x528a4) {
        constexpr std::uint32_t kEventBase = 0x12;
        constexpr std::uint32_t kEventCount = 0x54;
        constexpr std::uint32_t kDefault = 0x40ad2d;
        const auto event_target = [&](std::uint32_t event) {
            const std::uint32_t index =
                exe[file_offset(0x40ad94) + (event - kEventBase)];
            return read_u32(exe, file_offset(0x40ad44) + index * 4);
        };
        bool events = true;
        std::vector<std::uint32_t> routed;
        for (std::uint32_t event = kEventBase; event <= kEventBase + kEventCount;
             ++event) {
            const std::uint32_t target = event_target(event);
            if (target == kDefault) continue;
            routed.push_back(event);
            const auto action = poolup::game::app::event_action(event);
            bool matches = false;
            for (const auto& route : poolup::game::app::kEventRoutes) {
                if (route.event == event) {
                    matches = route.case_va == target && action == route.action;
                }
            }
            events = events && matches;
        }
        events = events &&
                 routed.size() == poolup::game::app::kEventRoutes.size();
        check(events,
              "event routes match byte table 0x40ad94 and jump table 0x40ad44");
        check(!poolup::game::app::event_action(0x13).has_value() &&
                  !poolup::game::app::event_action(0x67).has_value() &&
                  poolup::game::app::event_action(0x59) ==
                      poolup::game::app::EventAction::open_game,
              "unrouted events are ignored, 0x59 opens the game screen");

        constexpr std::uint32_t kItemBase = 0x3144;
        constexpr std::uint32_t kItemCount = 0x12;
        const auto item_target = [&](std::uint32_t id) {
            const std::uint32_t index =
                exe[file_offset(0x40ae18) + (id - kItemBase)];
            return read_u32(exe, file_offset(0x40adec) + index * 4);
        };
        bool items = true;
        std::size_t routed_items = 0;
        for (std::uint32_t id = kItemBase; id <= kItemBase + kItemCount; ++id) {
            const std::uint32_t target = item_target(id);
            if (target == kDefault) continue;
            ++routed_items;
            const auto action = poolup::game::app::item_action(
                static_cast<std::uint16_t>(id));
            bool matches = false;
            for (const auto& route : poolup::game::app::kItemRoutes) {
                if (route.id == id) {
                    matches = route.case_va == target && action == route.action;
                }
            }
            items = items && matches;
        }
        items = items && routed_items == poolup::game::app::kItemRoutes.size();
        check(items,
              "item routes match byte table 0x40ae18 and jump table 0x40adec");
        check(!poolup::game::app::item_action(0x3145).has_value() &&
                  !poolup::game::app::item_action(0x314d).has_value() &&
                  poolup::game::app::item_action(0x3156) ==
                      poolup::game::app::ItemAction::quit,
              "unrouted items are ignored, 0x3156 quits");
    }

    // --- 0x409e40 activation ----------------------------------------------
    {
        std::vector<std::string> calls;
        ActivatingScreen screen(0x2000, calls);

        screen.set_flag_6d(false);
        screen.set_flag_6e(true);
        screen.activate();
        check(calls.empty() && screen.flag_6e(),
              "activation without +0x6d keeps +0x6e and skips the +0xa0 hook");

        screen.set_flag_6d(true);
        screen.activate();
        check(calls == std::vector<std::string>{"hook.self"},
              "activation runs +0xa0 with 0x46ab18 pointing at the screen");
        check(!screen.flag_6e() && ScreenObject::activating_screen() == nullptr,
              "activation clears +0x6e and restores 0x46ab18");

        screen.activate();
        check(calls.size() == 1, "a second activation does not run the hook");
    }

    // --- 0x42af50 / 0x42b0a0 lifecycle -------------------------------------
    // 0x42af50 reuses a screen already found by 0x41a440. The same-ID branch
    // in 0x42b0a0 skips outgoing callbacks but still runs target callbacks.
    {
        std::vector<std::string> calls;
        ScreenManager manager([&](std::uint32_t) {
            calls.push_back("unexpected.cursor");
        });
        auto screen = std::make_unique<FakeScreen>(0x2000, calls);
        check(manager.register_screen(std::move(screen)),
              "screen object registers by ID (0x41a440)");
        (void)manager.show(0x2000, false);
        calls.clear();

        ScreenObject* result = manager.open(
            0x46a880, 0x2000, false,
            [&](std::uint32_t, ScreenId, ScreenManager&, std::uint32_t)
                -> std::unique_ptr<ScreenObject> {
                calls.push_back("factory");
                return nullptr;
            });

        check(result != nullptr && manager.active_screen() == result,
              "same-ID open returns and activates the existing object (0x42af50)");
        check(calls == std::vector<std::string>{
                           "target.activate", "target.show",
                           "target.invalidate", "target.paint"},
              "same-ID request skips outgoing/factory work but runs activation, show, invalidate and paint (0x42b0a0)");
    }

    // A missing screen sets the wait cursor, runs the outgoing +0xb0 callback,
    // constructs the requested object, resets the cursor and activates it.
    {
        std::vector<std::string> calls;
        ScreenManager manager([&](std::uint32_t cursor) {
            calls.push_back(cursor == kWaitCursor ? "cursor.wait"
                                                 : "cursor.default");
        });
        auto old_screen = std::make_unique<FakeScreen>(0x2007, calls);
        check(manager.register_screen(std::move(old_screen)),
              "outgoing screen registers by ID (0x41a440)");
        (void)manager.show(0x2007, false);
        calls.clear();

        ScreenObject* result = manager.open(
            0x46a880, 0x2000, false,
            [&](std::uint32_t class_key, ScreenId id, ScreenManager& owner,
                std::uint32_t flags) {
                calls.push_back("factory");
                check(class_key == 0x46a880 && id == 0x2000 &&
                          &owner == &manager && flags == 0,
                      "factory receives class key, screen ID, manager and flags (0x42ad30)");
                return std::make_unique<FakeScreen>(id, calls);
            });

        check(result != nullptr && result->id() == 0x2000,
              "missing screen is created and returned (0x42af50)");
        check(calls == std::vector<std::string>{
                           "cursor.wait", "old.prepare", "factory",
                           "cursor.default", "target.activate", "target.show",
                           "target.invalidate", "target.paint"},
              "new-screen request preserves manager and activation callback order (0x42af50/0x42b0a0)");
    }

    // --- 0x401 -> 0x2007, then event 0x59 -> 0x2000 -------------------------
    // Startup posts message 0x401, whose handler 0x40b380 opens screen 0x2007
    // with the class key of the catalog entry. Event 0x59 (0x40a4dc) then asks
    // for screen 0x2000. The manager reuses the existing screen and still runs
    // the incoming lifecycle callbacks (0x42b0a0).
    {
        std::vector<std::string> calls;
        ScreenManager manager;
        const auto factory = [&](std::uint32_t class_key, ScreenId id,
                                 ScreenManager&, std::uint32_t)
            -> std::unique_ptr<ScreenObject> {
            const ScreenClass* entry = screen_class_for_id(id);
            if (entry == nullptr || entry->tag != class_key) {
                calls.push_back("wrong.key");
                return nullptr;
            }
            calls.push_back(id == 0x2007 ? "create.intro" : "create.game");
            return std::make_unique<FakeScreen>(id, calls);
        };

        const ScreenClass* intro = screen_class_for_id(0x2007);
        const ScreenClass* game = screen_class_for_id(0x2000);
        check(intro != nullptr && game != nullptr,
              "startup catalog holds the intro and the game screen");
        if (intro != nullptr && game != nullptr) {
            calls.clear();
            (void)manager.open(intro->tag, 0x2007, false, factory);
            check(calls == std::vector<std::string>{
                               "create.intro", "target.activate",
                               "target.show", "target.invalidate",
                               "target.paint"},
                  "0x401 opens the intro screen through 0x42af50");

            calls.clear();
            (void)manager.open(game->tag, 0x2000, false, factory);
            check(calls == std::vector<std::string>{
                               "old.prepare", "create.game", "target.activate",
                               "target.show", "target.invalidate",
                               "target.paint"},
                  "event 0x59 creates the game screen after the intro leaves");

            calls.clear();
            (void)manager.open(game->tag, 0x2000, false, factory);
            check(calls == std::vector<std::string>{
                               "target.activate", "target.show",
                               "target.invalidate", "target.paint"},
                  "a repeated request for the active screen does not recreate it");
        }
    }

    return failures == 0 ? 0 : 1;
}
