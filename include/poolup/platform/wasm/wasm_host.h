#ifndef POOLUP_PLATFORM_WASM_HOST_H
#define POOLUP_PLATFORM_WASM_HOST_H

#include <poolup/game_core.h>
#include <poolup/platform.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace poolup::platform::wasm {

// Starts the game from a file already loaded in memory.
// Called by JavaScript after the user selects a package.
void start_game_from_file(const std::string& file_path);

// Runs a game frame (called by RequestAnimationFrame).
void run_frame_global();

// Loads the package (pre-installed ZIP or direct MSF) from the bytes.
// Returns 0 in case of success and a negative code in case of error.
int load_package(const std::uint8_t* data, std::size_t size,
                 std::string& error_message);

// Host WebAssembly. Implement platform interfaces using
// 2D canvas for rendering, Web Audio for audio and audio events
// navigator to input.
class WasmHost {
public:
    WasmHost();
    ~WasmHost();

    // Initialize the host with the canvas element ID.
    bool init(const std::string& canvas_id);

    // Creates the game nucleo and bootes it with the host interfaces.
    bool start_game();

    // Main loop called by browser (requestAnimationFrame).
    void run_frame();

    // Entrance routed by JavaScript.
    void key_down(int js_key_code);
    void key_up(int js_key_code);
    void mouse_move(int x, int y);
    void mouse_button(int button, bool pressed);
    void text_input(int code);

    [[nodiscard]] bool has_game() const { return game_ != nullptr; }

    // Returns platform interfaces to the game nucleo.
    poolup::platform::HostInterfaces& interfaces();

private:
    std::unique_ptr<poolup::game::GameCore> game_;
    poolup::platform::HostInterfaces host_;

    // WASM interface implementations.
    class WasmFramebuffer;
    class WasmInput;
    class WasmAudio;
    class WasmClock;
    class WasmStorage;
    class WasmLogger;
    class WasmCursor;

    WasmInput* input_raw_ = nullptr;

    std::unique_ptr<WasmFramebuffer> framebuffer_;
    std::unique_ptr<WasmInput> input_;
    std::unique_ptr<WasmAudio> audio_;
    std::unique_ptr<WasmClock> clock_;
    std::unique_ptr<WasmStorage> storage_;
    std::unique_ptr<WasmLogger> logger_;
    std::unique_ptr<WasmCursor> cursor_;

    double last_time_ms_ = 0.0;
    bool initialized_ = false;
};

} // namespace poolup::platform::wasm

#endif // POOLUP_PLATFORM_WASM_HOST_H
