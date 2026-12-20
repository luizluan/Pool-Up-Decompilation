#ifndef POOLUP_GAME_GAME_CORE_H
#define POOLUP_GAME_GAME_CORE_H

#include <poolup/game_state.h>
#include <poolup/platform.h>

#include <memory>
#include <string>

namespace poolup::game {

struct InitResult {
    bool success = false;
    std::string error_message;
};

class GameCore {
public:
    virtual ~GameCore() = default;
    [[nodiscard]] virtual InitResult init(const platform::HostInterfaces& host) = 0;
    virtual void update(float delta_seconds) = 0;
    virtual void render() = 0;
    virtual void handle_input() = 0;
    [[nodiscard]] virtual GameState state() const = 0;
    virtual void reset() = 0;
    virtual void shutdown() = 0;
    // Opens the intro screen 0x2007 (constructor 0x4148f0, event 2). Hosts
    // call it after init() to start like the original; its natural end opens
    // the game screen (event 0x59). Cores without an intro ignore it.
    virtual void start_intro() {}
};

[[nodiscard]] std::unique_ptr<GameCore> create_game_core();

} // namespace poolup::game

#endif // POOLUP_GAME_GAME_CORE_H
