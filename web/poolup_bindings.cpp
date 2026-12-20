#include <emscripten/bind.h>

#include <poolup/game_core.h>
#include <poolup/platform/wasm/wasm_host.h>

// Optional bindings (embind) and module entry point.
// The functions used by HTML are exported in C (see wasm_host.cpp).

EMSCRIPTEN_BINDINGS(poolup_wasm_bindings) {
    emscripten::function("poolup_start_game_embind",
                         &poolup::platform::wasm::start_game_from_file);
    emscripten::function("poolup_run_frame_embind",
                         &poolup::platform::wasm::run_frame_global);
}

int main() {
    return 0;
}
