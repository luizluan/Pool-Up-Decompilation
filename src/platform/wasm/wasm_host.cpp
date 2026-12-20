#include <poolup/platform/wasm/wasm_host.h>

#include <emscripten.h>
#include <emscripten/emscripten.h>

#include <poolup/import/normalizer.h>
#include <poolup/import/zip_reader.h>
#include <poolup/resources/msf_reader.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace poolup::platform::wasm {
namespace {

// MSF Bytes loaded from the user package (never versioned).
std::vector<std::uint8_t> g_msf_data;
// FR-005 executable bytes, when supplied; only its resources are read.
std::vector<std::uint8_t> g_exe_data;

std::string to_lower(std::string value) {
    for (char& c : value) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return value;
}

// Convert keyboard key to the enum Key of the nucleo.
poolup::platform::Input::Key js_key_to_key(int js_key_code) {
    switch (js_key_code) {
        case 27: return poolup::platform::Input::Key::esc;
        case 77: return poolup::platform::Input::Key::m;
        case 83: return poolup::platform::Input::Key::s;
        case 81: return poolup::platform::Input::Key::q;
        case 78: return poolup::platform::Input::Key::n;
        case 80: return poolup::platform::Input::Key::p;
        case 67: return poolup::platform::Input::Key::c;
        case 49: return poolup::platform::Input::Key::one;
        case 50: return poolup::platform::Input::Key::two;
        case 38: return poolup::platform::Input::Key::up;
        case 40: return poolup::platform::Input::Key::down;
        case 37: return poolup::platform::Input::Key::left;
        case 39: return poolup::platform::Input::Key::right;
        case 32: return poolup::platform::Input::Key::space;
        case 13: return poolup::platform::Input::Key::enter;
        case 17: return poolup::platform::Input::Key::ctrl;
        default: return poolup::platform::Input::Key::unknown;
    }
}

constexpr std::size_t kKeyCount = 256;

} // namespace

// ============================================================================
// WasmFramebuffer
// ============================================================================

class WasmHost::WasmFramebuffer : public poolup::platform::Framebuffer {
public:
    WasmFramebuffer(int width, int height)
        : width_(width), height_(height) {
        pixels_.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4,
                       0);
    }

    [[nodiscard]] int width() const override { return width_; }
    [[nodiscard]] int height() const override { return height_; }
    [[nodiscard]] std::uint8_t* pixels() override { return pixels_.data(); }
    [[nodiscard]] const std::uint8_t* pixels() const override {
        return pixels_.data();
    }
    [[nodiscard]] size_t row_bytes() const override {
        return static_cast<size_t>(width_) * 4;
    }

    void present() override {
        const int ptr = static_cast<int>(
            reinterpret_cast<std::uintptr_t>(pixels_.data()));
        EM_ASM_ARGS({
            if (typeof document === 'undefined') return; // headless (Node)
            var canvas = document.getElementById('poolup-canvas');
            if (!canvas) return;
            var ctx = canvas.getContext('2d');
            var imageData = ctx.createImageData($0, $1);
            imageData.data.set(new Uint8ClampedArray(HEAPU8.buffer, $2, $0 * $1 * 4));
            ctx.putImageData(imageData, 0, 0);
        }, width_, height_, ptr);
    }

private:
    int width_;
    int height_;
    std::vector<std::uint8_t> pixels_;
};

// ============================================================================
// WasmInput
// ============================================================================

class WasmHost::WasmInput : public poolup::platform::Input {
public:
    [[nodiscard]] bool key_pressed(Key key) const override {
        return pressed_keys_[static_cast<uint32_t>(key)];
    }
    [[nodiscard]] bool key_released(Key key) const override {
        return released_keys_[static_cast<uint32_t>(key)];
    }
    [[nodiscard]] bool key_held(Key key) const override {
        return held_keys_[static_cast<uint32_t>(key)];
    }

    [[nodiscard]] int mouse_x() const override { return mouse_x_; }
    [[nodiscard]] int mouse_y() const override { return mouse_y_; }
    [[nodiscard]] int mouse_dx() const override { return mouse_dx_; }
    [[nodiscard]] int mouse_dy() const override { return mouse_dy_; }
    [[nodiscard]] bool mouse_button_pressed(int button) const override {
        return button >= 0 && button < static_cast<int>(mouse_buttons_.size())
                   ? mouse_buttons_[static_cast<std::size_t>(button)]
                   : false;
    }

    bool poll() override { return true; }

    std::vector<std::uint8_t> take_typed_chars() override {
        return std::exchange(typed_, {});
    }
    void on_char(int code) {
        if (code >= 0 && code < 256) typed_.push_back(static_cast<std::uint8_t>(code));
    }

    // Clear the pressionado/solto flags at the end of each frame.
    void clear_frame() {
        pressed_keys_.fill(false);
        released_keys_.fill(false);
        mouse_dx_ = 0;
        mouse_dy_ = 0;
    }

    void on_key_down(int js_key_code) {
        auto key = js_key_to_key(js_key_code);
        if (key != Key::unknown) {
            const auto k = static_cast<std::uint32_t>(key);
            held_keys_[k] = true;
            pressed_keys_[k] = true;
        }
    }
    void on_key_up(int js_key_code) {
        auto key = js_key_to_key(js_key_code);
        if (key != Key::unknown) {
            const auto k = static_cast<std::uint32_t>(key);
            held_keys_[k] = false;
            released_keys_[k] = true;
        }
    }
    void on_mouse_move(int x, int y) {
        mouse_dx_ = x - mouse_x_;
        mouse_dy_ = y - mouse_y_;
        mouse_x_ = x;
        mouse_y_ = y;
    }
    void on_mouse_button(int button, bool pressed) {
        if (button >= 0 && button < static_cast<int>(mouse_buttons_.size())) {
            mouse_buttons_[static_cast<std::size_t>(button)] = pressed;
        }
    }

private:
    std::vector<std::uint8_t> typed_;
    std::array<bool, kKeyCount> pressed_keys_{};
    std::array<bool, kKeyCount> released_keys_{};
    std::array<bool, kKeyCount> held_keys_{};
    int mouse_x_ = 0;
    int mouse_y_ = 0;
    int mouse_dx_ = 0;
    int mouse_dy_ = 0;
    std::array<bool, 8> mouse_buttons_{};
};

// ============================================================================
// WasmAudio
// ============================================================================

class WasmHost::WasmAudio : public poolup::platform::Audio {
public:
    int play_sound(std::span<const std::uint8_t> pcm,
                   int sample_rate) override {
        if (pcm.empty()) return -1;
        const int ptr = static_cast<int>(
            reinterpret_cast<std::uintptr_t>(pcm.data()));
        const int handle = next_handle_++;
        EM_ASM_ARGS({
            if (typeof window === 'undefined') return; // headless (Node)
            var audioCtx = window.poolupAudioContext;
            if (!audioCtx) {
                audioCtx = new (window.AudioContext ||
                              window.webkitAudioContext)();
                window.poolupAudioContext = audioCtx;
            }
            // Browsers start the context suspended until a user gesture; resume
            // it here and from the page's first click or key press.
            if (audioCtx.state === 'suspended') audioCtx.resume();
            var buffer = audioCtx.createBuffer(1, $1, $0);
            var data = buffer.getChannelData(0);
            for (var i = 0; i < $1; i++) {
                data[i] = (HEAPU8[$2 + i] - 128) / 128.0;
            }
            var source = audioCtx.createBufferSource();
            source.buffer = buffer;
            source.connect(audioCtx.destination);
            var sounds = window.poolupSounds || (window.poolupSounds = {});
            sounds[$3] = source;
            source.onended = function() { delete sounds[$3]; };
            source.start();
        }, sample_rate, static_cast<int>(pcm.size()), ptr, handle);
        return handle;
    }

    void stop_sound(int handle) override {
        EM_ASM_ARGS({
            if (typeof window === 'undefined' || !window.poolupSounds) return;
            var source = window.poolupSounds[$0];
            if (source) {
                try { source.stop(); } catch (e) {}
                delete window.poolupSounds[$0];
            }
        }, handle);
    }

    bool play_music(std::span<const std::uint8_t> pcm,
                    int sample_rate,
                    bool loop) override {
        if (pcm.empty()) return false;
        const int ptr = static_cast<int>(
            reinterpret_cast<std::uintptr_t>(pcm.data()));
        EM_ASM_ARGS({
            if (typeof window === 'undefined') return; // headless (Node)
            var audioCtx = window.poolupAudioContext;
            if (!audioCtx) {
                audioCtx = new (window.AudioContext ||
                              window.webkitAudioContext)();
                window.poolupAudioContext = audioCtx;
            }
            // Browsers start the context suspended until a user gesture; resume
            // it here and from the page's first click or key press.
            if (audioCtx.state === 'suspended') audioCtx.resume();
            if (window.poolupMusicSource) {
                try { window.poolupMusicSource.stop(); } catch (e) {}
            }
            var buffer = audioCtx.createBuffer(1, $1, $0);
            var data = buffer.getChannelData(0);
            for (var i = 0; i < $1; i++) {
                data[i] = (HEAPU8[$2 + i] - 128) / 128.0;
            }
            var source = audioCtx.createBufferSource();
            source.buffer = buffer;
            source.loop = !!$3;
            source.connect(audioCtx.destination);
            source.start();
            window.poolupMusicSource = source;
        }, sample_rate, static_cast<int>(pcm.size()), ptr, loop ? 1 : 0);
        return true;
    }

    void stop_music() override {
        EM_ASM({
            if (typeof window === 'undefined') return; // headless (Node)
            if (window.poolupMusicSource) {
                try { window.poolupMusicSource.stop(); } catch (e) {}
                window.poolupMusicSource = null;
            }
        });
    }

    void set_music_volume(float volume) override {
        EM_ASM_ARGS({
            if (window.poolupMusicSource) {
                window.poolupMusicSource.disconnect();
            }
        }, volume);
    }

    void set_sfx_volume(float volume) override { (void)volume; }
    void set_master_volume(float volume) override { (void)volume; }
    void update() override {}

private:
    int next_handle_ = 1;
};

// ============================================================================
// WasmClock
// ============================================================================

class WasmHost::WasmClock : public poolup::platform::Clock {
public:
    [[nodiscard]] float delta_time() override {
        const double now = emscripten_get_now();
        float dt = static_cast<float>((now - last_time_ms_) / 1000.0);
        last_time_ms_ = now;
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.25f) dt = 0.25f;
        return dt;
    }
    [[nodiscard]] std::uint64_t now_ms() override {
        return static_cast<std::uint64_t>(emscripten_get_now());
    }

private:
    double last_time_ms_ = emscripten_get_now();
};

// ============================================================================
// WasmStorage
// ============================================================================

// The browser has no poolemup.ini: every key lives in localStorage under
// the "poolup:" prefix, byte for byte (charCodeAt/fromCharCode).
class WasmHost::WasmStorage : public poolup::platform::Storage {
public:
    [[nodiscard]] std::vector<std::uint8_t> read(
        std::string_view key) override {
        if (key == "game/PoolEmUp.MSF") return g_msf_data;
        if (key == "game/Pool 'm Up.exe") return g_exe_data;
        const std::string name(key);
        const int length = EM_ASM_INT(
            {
                var value = null;
                try {
                    value = localStorage.getItem('poolup:' + UTF8ToString($0));
                } catch (e) {
                }
                return value === null ? -1 : value.length;
            },
            name.c_str());
        if (length < 0) return {};
        std::vector<std::uint8_t> data(static_cast<std::size_t>(length));
        EM_ASM_ARGS(
            {
                var value = String();
                try {
                    value = localStorage.getItem('poolup:' + UTF8ToString($0)) || String();
                } catch (e) {
                }
                for (var i = 0; i < value.length; ++i) {
                    HEAPU8[$1 + i] = value.charCodeAt(i) & 0xff;
                }
            },
            name.c_str(), data.data());
        return data;
    }

    void write(std::string_view key, std::span<const std::uint8_t> data) override {
        const std::string name(key);
        EM_ASM_ARGS(
            {
                var text = String();
                for (var i = 0; i < $2; ++i) {
                    text += String.fromCharCode(HEAPU8[$1 + i]);
                }
                try {
                    localStorage.setItem('poolup:' + UTF8ToString($0), text);
                } catch (e) {
                }
            },
            name.c_str(), data.data(), static_cast<int>(data.size()));
    }

    [[nodiscard]] bool exists(std::string_view key) override {
        if (key == "game/PoolEmUp.MSF") return !g_msf_data.empty();
        if (key == "game/Pool 'm Up.exe") return !g_exe_data.empty();
        const std::string name(key);
        return EM_ASM_INT(
                   {
                       try {
                           return localStorage.getItem('poolup:' + UTF8ToString($0)) ===
                                      null
                                  ? 0
                                  : 1;
                       } catch (e) {
                           return 0;
                       }
                   },
                   name.c_str()) != 0;
    }

    void remove(std::string_view key) override {
        const std::string name(key);
        EM_ASM_ARGS(
            {
                try {
                    localStorage.removeItem('poolup:' + UTF8ToString($0));
                } catch (e) {
                }
            },
            name.c_str());
    }
};

// ============================================================================
// WasmCursor
// ============================================================================

// CSS cursor on the canvas: the RGBA image becomes a PNG data URL with its
// hotspot; nullptr restores the browser's default arrow.
class WasmHost::WasmCursor : public poolup::platform::Cursor {
public:
    explicit WasmCursor(std::string canvas_id) : canvas_id_(std::move(canvas_id)) {}

    void set_cursor(const poolup::platform::CursorImage* image) override {
        const auto id = static_cast<int>(reinterpret_cast<std::uintptr_t>(canvas_id_.c_str()));
        if (image == nullptr || image->rgba.empty()) {
            EM_ASM_ARGS({
                if (typeof document === 'undefined') return;
                var canvas = document.getElementById(UTF8ToString($0));
                if (canvas) canvas.style.cursor = 'default';
            }, id);
            return;
        }
        EM_ASM_ARGS({
            if (typeof document === 'undefined') return;
            var canvas = document.getElementById(UTF8ToString($0));
            if (!canvas) return;
            var w = $2;
            var h = $3;
            var shape = document.createElement('canvas');
            shape.width = w;
            shape.height = h;
            var context = shape.getContext('2d');
            var pixels = context.createImageData(w, h);
            pixels.data.set(HEAPU8.subarray($1, $1 + w * h * 4));
            context.putImageData(pixels, 0, 0);
            canvas.style.cursor = 'url(' + shape.toDataURL('image/png') + ') ' +
                                  $4 + ' ' + $5 + ', default';
        }, id, static_cast<int>(reinterpret_cast<std::uintptr_t>(image->rgba.data())),
           image->width, image->height, image->hot_x, image->hot_y);
    }

private:
    std::string canvas_id_;
};

// ============================================================================
// WasmLogger
// ============================================================================

class WasmHost::WasmLogger : public poolup::platform::Logger {
public:
    void log(std::string_view message) override {
        const std::string text(message);
        EM_ASM_ARGS({ console.log(UTF8ToString($0)); },
                    static_cast<int>(reinterpret_cast<std::uintptr_t>(text.c_str())));
    }
    void warn(std::string_view message) override {
        const std::string text(message);
        EM_ASM_ARGS({ console.warn(UTF8ToString($0)); },
                    static_cast<int>(reinterpret_cast<std::uintptr_t>(text.c_str())));
    }
    void error(std::string_view message) override {
        const std::string text(message);
        EM_ASM_ARGS({ console.error(UTF8ToString($0)); },
                    static_cast<int>(reinterpret_cast<std::uintptr_t>(text.c_str())));
    }
};

// ============================================================================
// WasmHost
// ============================================================================

WasmHost::WasmHost() = default;

WasmHost::~WasmHost() = default;

bool WasmHost::init(const std::string& canvas_id) {
    const std::string id(canvas_id);
    EM_ASM_ARGS({
        if (typeof document === 'undefined') return; // headless (Node)
        var canvas = document.getElementById(UTF8ToString($0));
        if (!canvas) {
            canvas = document.createElement('canvas');
            canvas.id = UTF8ToString($0);
            canvas.width = 640;
            canvas.height = 480;
            document.body.appendChild(canvas);
        }
        canvas.width = 640;
        canvas.height = 480;
        canvas.tabIndex = 0;
    }, static_cast<int>(reinterpret_cast<std::uintptr_t>(id.c_str())));

    framebuffer_ = std::make_unique<WasmFramebuffer>(640, 480);
    input_ = std::make_unique<WasmInput>();
    audio_ = std::make_unique<WasmAudio>();
    clock_ = std::make_unique<WasmClock>();
    storage_ = std::make_unique<WasmStorage>();
    logger_ = std::make_unique<WasmLogger>();
    cursor_ = std::make_unique<WasmCursor>(id);

    input_raw_ = input_.get();

    host_.framebuffer = std::move(framebuffer_);
    host_.input = std::move(input_);
    host_.audio = std::move(audio_);
    host_.clock = std::move(clock_);
    host_.storage = std::move(storage_);
    host_.logger = std::move(logger_);
    host_.cursor = std::move(cursor_);

    last_time_ms_ = emscripten_get_now();
    initialized_ = true;
    return true;
}

bool WasmHost::start_game() {
    if (!initialized_) return false;
    game_ = poolup::game::create_game_core();
    const auto result = game_->init(host_);
    if (result.success) game_->start_intro();  // original opens screen 0x2007 first
    return result.success;
}

void WasmHost::run_frame() {
    if (!initialized_ || !game_) return;

    const float dt = host_.clock->delta_time();
    game_->update(dt);
    game_->handle_input();
    game_->render();
    host_.framebuffer->present();
    host_.audio->update();

    if (input_raw_) input_raw_->clear_frame();
}

poolup::platform::HostInterfaces& WasmHost::interfaces() {
    return host_;
}

void WasmHost::key_down(int js_key_code) {
    if (input_raw_) input_raw_->on_key_down(js_key_code);
}
void WasmHost::key_up(int js_key_code) {
    if (input_raw_) input_raw_->on_key_up(js_key_code);
}
void WasmHost::mouse_move(int x, int y) {
    if (input_raw_) input_raw_->on_mouse_move(x, y);
}
void WasmHost::text_input(int code) {
    if (input_raw_) input_raw_->on_char(code);
}
void WasmHost::mouse_button(int button, bool pressed) {
    if (input_raw_) input_raw_->on_mouse_button(button, pressed);
}

// ============================================================================
// Package loading
// ============================================================================

int load_package(const std::uint8_t* data, std::size_t size,
                 std::string& error_message) {
    if (!data || size == 0) {
        error_message = " empty file";
        return -1;
    }

    const std::span<const std::byte> bytes(
        reinterpret_cast<const std::byte*>(data), size);

    // Case 1: the file ja and MSF.
    resources::msf::MsfsArchive archive;
    if (resources::msf::inspect_msf(bytes, archive) ==
        resources::msf::MsfsError::ok) {
        g_msf_data.assign(data, data + size);
        return 0;
    }

    // Case 2: Pre-installed ZIP containing .../PoolEmUp.MSF.
    const auto inspection = import::inspect_zip(bytes);
    if (inspection.error != import::ZipError::ok) {
        error_message = " File is neither a valid MSF nor a valid ZIP";
        return -2;
    }

    for (std::size_t i = 0; i < inspection.entries.size(); ++i) {
        const auto& entry = inspection.entries[i];
        if (entry.is_directory) continue;
        if (!to_lower(entry.path).ends_with("poolemup.msf")) continue;

        auto [err, extracted] =
            import::extract_entry(bytes, inspection, i);
        if (err != import::ZipError::ok) {
            error_message = " Failed to extract PoolEmUp.MSF from the ZIP";
            return -3;
        }

        const std::span<const std::byte> msf(extracted.data(),
                                            extracted.size());
        resources::msf::MsfsArchive inner;
        if (resources::msf::inspect_msf(msf, inner) !=
            resources::msf::MsfsError::ok) {
            error_message = " Invalid PoolEmUp.MSF inside ZIP";
            return -4;
        }

        g_msf_data.assign(
            reinterpret_cast<const std::uint8_t*>(extracted.data()),
            reinterpret_cast<const std::uint8_t*>(extracted.data()) +
                extracted.size());

        // The executable of the same ZIP, for its cursor resources.
        for (std::size_t j = 0; j < inspection.entries.size(); ++j) {
            const auto& exe_entry = inspection.entries[j];
            if (exe_entry.is_directory) continue;
            const std::string path = to_lower(exe_entry.path);
            if (path != "pool 'm up.exe" && !path.ends_with("/pool 'm up.exe")) continue;
            auto [exe_err, exe] = import::extract_entry(bytes, inspection, j);
            if (exe_err != import::ZipError::ok) break;
            auto checked = import::load_runtime_executable(std::move(exe));
            if (!checked.data.empty()) {
                const auto* exe_bytes =
                    reinterpret_cast<const std::uint8_t*>(checked.data.data());
                g_exe_data.assign(exe_bytes, exe_bytes + checked.data.size());
            }
            break;
        }
        return 0;
    }

    error_message = "PoolEmUp.MSF not found in the ZIP";
    return -5;
}

namespace {

WasmHost* g_wasm_host = nullptr;

bool ensure_started_impl() {
    if (!g_wasm_host) {
        g_wasm_host = new WasmHost();
        if (!g_wasm_host->init("poolup-canvas")) return false;
    }
    return g_wasm_host->start_game();
}

} // namespace

bool start_game_global() { return ensure_started_impl(); }

void run_frame_global() {
    if (g_wasm_host) g_wasm_host->run_frame();
}

void key_down_global(int code) {
    if (g_wasm_host) g_wasm_host->key_down(code);
}

void key_up_global(int code) {
    if (g_wasm_host) g_wasm_host->key_up(code);
}

void mouse_move_global(int x, int y) {
    if (g_wasm_host) g_wasm_host->mouse_move(x, y);
}

void text_input_global(int code) {
    if (g_wasm_host) g_wasm_host->text_input(code);
}

void mouse_button_global(int button, bool pressed) {
    if (g_wasm_host) g_wasm_host->mouse_button(button, pressed);
}

bool has_game_global() {
    return g_wasm_host != nullptr && g_wasm_host->has_game();
}

void store_executable(const std::uint8_t* data, std::size_t size) {
    g_exe_data.assign(data, data + size);
}

void start_game_from_file(const std::string& /*file_path*/) {
    ensure_started_impl();
}

} // namespace poolup::platform::wasm

namespace poolup::platform::wasm {
bool start_game_global();
void run_frame_global();
void key_down_global(int code);
void key_up_global(int code);
void mouse_move_global(int x, int y);
void mouse_button_global(int button, bool pressed);
void text_input_global(int code);
bool has_game_global();
void store_executable(const std::uint8_t* data, std::size_t size);
} // namespace poolup::platform::wasm

// ============================================================================
// C exports for JavaScript (ccall).
// ============================================================================

extern "C" {

EMSCRIPTEN_KEEPALIVE int poolup_load_package(const std::uint8_t* data,
                                             int size) {
    std::string error;
    const int result = poolup::platform::wasm::load_package(
        data, static_cast<std::size_t>(size), error);
    if (result != 0) {
        EM_ASM_ARGS({ console.error(UTF8ToString($0)); },
                    static_cast<int>(reinterpret_cast<std::uintptr_t>(
                        error.c_str())));
        return result;
    }
    return poolup::platform::wasm::start_game_global() ? 0 : -6;
}

// Supplies Pool 'm Up.exe before poolup_load_package starts the game.
// Returns 0 when the FR-005 hash matches.
EMSCRIPTEN_KEEPALIVE int poolup_load_executable(const std::uint8_t* data, int size) {
    if (!data || size <= 0) return -1;
    const auto* bytes = reinterpret_cast<const std::byte*>(data);
    auto checked = poolup::import::load_runtime_executable(
        std::vector<std::byte>(bytes, bytes + size));
    if (checked.data.empty()) {
        EM_ASM_ARGS({ console.warn(UTF8ToString($0)); },
                    static_cast<int>(reinterpret_cast<std::uintptr_t>(
                        checked.error_message.c_str())));
        return -2;
    }
    poolup::platform::wasm::store_executable(
        reinterpret_cast<const std::uint8_t*>(checked.data.data()), checked.data.size());
    return 0;
}

EMSCRIPTEN_KEEPALIVE void poolup_run_frame() {
    poolup::platform::wasm::run_frame_global();
}

EMSCRIPTEN_KEEPALIVE void poolup_key_down(int code) {
    poolup::platform::wasm::key_down_global(code);
}

EMSCRIPTEN_KEEPALIVE void poolup_key_up(int code) {
    poolup::platform::wasm::key_up_global(code);
}

EMSCRIPTEN_KEEPALIVE void poolup_mouse_move(int x, int y) {
    poolup::platform::wasm::mouse_move_global(x, y);
}

EMSCRIPTEN_KEEPALIVE void poolup_text_input(int code) {
    poolup::platform::wasm::text_input_global(code);
}

EMSCRIPTEN_KEEPALIVE void poolup_mouse_button(int button, int pressed) {
    poolup::platform::wasm::mouse_button_global(button, pressed != 0);
}

EMSCRIPTEN_KEEPALIVE int poolup_has_game() {
    return poolup::platform::wasm::has_game_global() ? 1 : 0;
}

} // extern "C"

