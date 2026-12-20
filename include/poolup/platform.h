#ifndef POOLUP_PLATFORM_H
#define POOLUP_PLATFORM_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace poolup::platform {

class Framebuffer {
public:
    virtual ~Framebuffer() = default;
    [[nodiscard]] virtual int width() const = 0;
    [[nodiscard]] virtual int height() const = 0;
    [[nodiscard]] virtual std::uint8_t* pixels() = 0;
    [[nodiscard]] virtual const std::uint8_t* pixels() const = 0;
    [[nodiscard]] virtual size_t row_bytes() const = 0;
    virtual void present() = 0;
};

class Input {
public:
    virtual ~Input() = default;
    enum class Key : uint32_t {
        unknown = 0, esc, m, s, q, n, p, c, one, two, up, down, left, right,
        space, enter, ctrl, mouse_left, mouse_right, count
    };
    [[nodiscard]] virtual bool key_pressed(Key key) const = 0;
    [[nodiscard]] virtual bool key_released(Key key) const = 0;
    [[nodiscard]] virtual bool key_held(Key key) const = 0;
    [[nodiscard]] virtual int mouse_x() const = 0;
    [[nodiscard]] virtual int mouse_y() const = 0;
    [[nodiscard]] virtual int mouse_dx() const = 0;
    [[nodiscard]] virtual int mouse_dy() const = 0;
    [[nodiscard]] virtual bool mouse_button_pressed(int button) const = 0;
    virtual bool poll() = 0;
    // Characters typed since the last frame (WM_CHAR / keydown text), one
    // byte each in the ANSI code page: 8 backspace, 13 enter, others as
    // typed. Drained by the call. The default is no text input.
    [[nodiscard]] virtual std::vector<std::uint8_t> take_typed_chars() {
        return {};
    }
};

class Audio {
public:
    virtual ~Audio() = default;
    // Returns a handle (>= 0) or -1. stop_sound ends that sound if it plays.
    virtual int play_sound(std::span<const std::uint8_t> pcm, int sample_rate) = 0;
    virtual void stop_sound(int handle) = 0;
    virtual bool play_music(std::span<const std::uint8_t> pcm, int sample_rate, bool loop) = 0;
    virtual void stop_music() = 0;
    virtual void set_music_volume(float volume) = 0;
    virtual void set_sfx_volume(float volume) = 0;
    virtual void set_master_volume(float volume) = 0;
    virtual void update() = 0;
};

class Clock {
public:
    virtual ~Clock() = default;
    [[nodiscard]] virtual float delta_time() = 0;
    [[nodiscard]] virtual uint64_t now_ms() = 0;
};

class Storage {
public:
    virtual ~Storage() = default;
    [[nodiscard]] virtual std::vector<std::uint8_t> read(std::string_view key) = 0;
    virtual void write(std::string_view key, std::span<const std::uint8_t> data) = 0;
    [[nodiscard]] virtual bool exists(std::string_view key) = 0;
    virtual void remove(std::string_view key) = 0;
};

class Logger {
public:
    virtual ~Logger() = default;
    virtual void log(std::string_view message) = 0;
    virtual void warn(std::string_view message) = 0;
    virtual void error(std::string_view message) = 0;
};

// A mouse cursor: top-down RGBA rows (alpha 0 or 255) and its hotspot.
struct CursorImage {
    int width = 0;
    int height = 0;
    int hot_x = 0;
    int hot_y = 0;
    std::vector<std::uint8_t> rgba;
};

// Mouse cursor over the game area. The original calls SetCursor through
// FUN_0042df80; nullptr selects the host's default arrow (IDC_ARROW).
class Cursor {
public:
    virtual ~Cursor() = default;
    virtual void set_cursor(const CursorImage* image) = 0;
};

struct HostInterfaces {
    std::unique_ptr<Framebuffer> framebuffer;
    std::unique_ptr<Input> input;
    std::unique_ptr<Audio> audio;
    std::unique_ptr<Clock> clock;
    std::unique_ptr<Storage> storage;
    std::unique_ptr<Logger> logger;
    std::unique_ptr<Cursor> cursor;  // optional
};

} // namespace poolup::platform

#endif // POOLUP_PLATFORM_H
