#include <poolup/game_core.h>
#include <poolup/import/normalizer.h>
#include <poolup/platform.h>

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <windowsx.h>
#include <mmsystem.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace {

// ---------------------------------------------------------------------------
// Framebuffer: RGBA8888 in memory, presented as BGRA in Win32.
// ---------------------------------------------------------------------------
class Win32Framebuffer : public poolup::platform::Framebuffer {
public:
    Win32Framebuffer(HWND hwnd, int width, int height)
        : hwnd_(hwnd), width_(width), height_(height),
          pixels_(static_cast<size_t>(width) * static_cast<size_t>(height) * 4),
          bgra_(pixels_.size()) {}

    ~Win32Framebuffer() override { release_back_buffer(); }

    [[nodiscard]] int width() const override { return width_; }
    [[nodiscard]] int height() const override { return height_; }
    [[nodiscard]] std::uint8_t* pixels() override { return pixels_.data(); }
    [[nodiscard]] const std::uint8_t* pixels() const override { return pixels_.data(); }
    [[nodiscard]] size_t row_bytes() const override {
        return static_cast<size_t>(width_) * 4;
    }

    void present() override {
        const size_t n = pixels_.size();
        for (size_t i = 0; i + 3 < n; i += 4) {
            bgra_[i + 0] = pixels_[i + 2];
            bgra_[i + 1] = pixels_[i + 1];
            bgra_[i + 2] = pixels_[i + 0];
            bgra_[i + 3] = 255;
        }

        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = width_;
        bmi.bmiHeader.biHeight = -height_; // top-down
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        RECT rc{};
        GetClientRect(hwnd_, &rc);
        const int cw = rc.right - rc.left;
        const int ch = rc.bottom - rc.top;
        if (cw <= 0 || ch <= 0) return;

        HDC window_dc = GetDC(hwnd_);
        if (!window_dc) return;
        if (!ensure_back_buffer(window_dc, cw, ch)) {
            ReleaseDC(hwnd_, window_dc);
            return;
        }

        // Everything below draws into the off-screen back buffer: the
        // letterbox bars and the scaled frame are composed there, then a
        // single BitBlt reaches the window. Drawing the two steps straight
        // to the window DC (as before) flashed black between them.
        FillRect(back_dc_, &rc, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));

        const double scale = std::min(
            static_cast<double>(cw) / static_cast<double>(width_),
            static_cast<double>(ch) / static_cast<double>(height_));
        const int dw = static_cast<int>(static_cast<double>(width_) * scale);
        const int dh = static_cast<int>(static_cast<double>(height_) * scale);
        const int dx = (cw - dw) / 2;
        const int dy = (ch - dh) / 2;

        // StretchDIBits defaults to BLACKONWHITE, a 1-bpp-oriented mode that
        // corrupts colour when the client area isn't exactly width_ x
        // height_ (speckled magenta/cyan/green pixels on any downscale).
        // HALFTONE blends properly; it needs SetBrushOrgEx right after per
        // the Win32 docs, or the brush origin drifts.
        SetStretchBltMode(back_dc_, HALFTONE);
        SetBrushOrgEx(back_dc_, 0, 0, nullptr);
        StretchDIBits(back_dc_, dx, dy, dw, dh,
                      0, 0, width_, height_, bgra_.data(), &bmi,
                      DIB_RGB_COLORS, SRCCOPY);
        BitBlt(window_dc, 0, 0, cw, ch, back_dc_, 0, 0, SRCCOPY);
        ReleaseDC(hwnd_, window_dc);
    }

private:
    // Creates (or resizes) the off-screen back buffer the client area is
    // composed into before the single blit to the window.
    bool ensure_back_buffer(HDC window_dc, int cw, int ch) {
        if (back_dc_ && back_w_ == cw && back_h_ == ch) return true;
        release_back_buffer();
        back_dc_ = CreateCompatibleDC(window_dc);
        if (!back_dc_) return false;
        back_bitmap_ = CreateCompatibleBitmap(window_dc, cw, ch);
        if (!back_bitmap_) {
            DeleteDC(back_dc_);
            back_dc_ = nullptr;
            return false;
        }
        back_old_bitmap_ = static_cast<HBITMAP>(SelectObject(back_dc_, back_bitmap_));
        back_w_ = cw;
        back_h_ = ch;
        return true;
    }

    void release_back_buffer() {
        if (back_dc_ && back_old_bitmap_) SelectObject(back_dc_, back_old_bitmap_);
        if (back_bitmap_) DeleteObject(back_bitmap_);
        if (back_dc_) DeleteDC(back_dc_);
        back_dc_ = nullptr;
        back_bitmap_ = nullptr;
        back_old_bitmap_ = nullptr;
        back_w_ = -1;
        back_h_ = -1;
    }

    HWND hwnd_;
    int width_;
    int height_;
    std::vector<std::uint8_t> pixels_;
    std::vector<std::uint8_t> bgra_;

    HDC back_dc_ = nullptr;
    HBITMAP back_bitmap_ = nullptr;
    HBITMAP back_old_bitmap_ = nullptr;
    int back_w_ = -1;
    int back_h_ = -1;
};

// ---------------------------------------------------------------------------
// Input: keyboard + mouse, with "pressured" states in this frame.
// ---------------------------------------------------------------------------
class Win32Input : public poolup::platform::Input {
public:
    // hwnd/logical size let on_mouse_move() undo the same letterbox
    // scale/offset Win32Framebuffer::present() applies, so widget hit
    // tests (which work in logical 640x480 space) still line up when the
    // client area isn't exactly that size.
    Win32Input(HWND hwnd, int logical_width, int logical_height)
        : hwnd_(hwnd), logical_width_(logical_width),
          logical_height_(logical_height) {}

    [[nodiscard]] bool key_pressed(Key key) const override {
        return lookup(pressed_, vk_for(key));
    }
    [[nodiscard]] bool key_released(Key key) const override {
        return lookup(released_, vk_for(key));
    }
    [[nodiscard]] bool key_held(Key key) const override {
        return lookup(held_, vk_for(key));
    }

    [[nodiscard]] int mouse_x() const override { return mouse_x_; }
    [[nodiscard]] int mouse_y() const override { return mouse_y_; }
    [[nodiscard]] int mouse_dx() const override { return mouse_dx_; }
    [[nodiscard]] int mouse_dy() const override { return mouse_dy_; }
    [[nodiscard]] bool mouse_button_pressed(int button) const override {
        return button >= 0 && button < static_cast<int>(mouse_buttons_.size())
                   ? mouse_buttons_[static_cast<size_t>(button)]
                   : false;
    }

    // Message pump is made in main loop; poll() only
    // confirms that the host is active.
    bool poll() override { return true; }

    std::vector<std::uint8_t> take_typed_chars() override {
        return std::exchange(typed_, {});
    }
    void on_char(uint32_t code) {
        if (code < 256) typed_.push_back(static_cast<std::uint8_t>(code));
    }

    void begin_frame() {
        pressed_.fill(false);
        released_.fill(false);
        mouse_dx_ = 0;
        mouse_dy_ = 0;
    }

    void on_key_down(uint32_t vk) {
        if (vk < held_.size() && !held_[vk]) {
            held_[vk] = true;
            pressed_[vk] = true;
        }
    }
    void on_key_up(uint32_t vk) {
        if (vk < held_.size()) {
            held_[vk] = false;
            released_[vk] = true;
        }
    }
    void on_mouse_move(int client_x, int client_y) {
        RECT rc{};
        int x = client_x;
        int y = client_y;
        if (GetClientRect(hwnd_, &rc)) {
            const int cw = rc.right - rc.left;
            const int ch = rc.bottom - rc.top;
            if (cw > 0 && ch > 0 && logical_width_ > 0 && logical_height_ > 0) {
                const double scale = std::min(
                    static_cast<double>(cw) / static_cast<double>(logical_width_),
                    static_cast<double>(ch) / static_cast<double>(logical_height_));
                if (scale > 0.0) {
                    const int dw = static_cast<int>(static_cast<double>(logical_width_) * scale);
                    const int dh = static_cast<int>(static_cast<double>(logical_height_) * scale);
                    const int dx = (cw - dw) / 2;
                    const int dy = (ch - dh) / 2;
                    x = static_cast<int>(std::lround((client_x - dx) / scale));
                    y = static_cast<int>(std::lround((client_y - dy) / scale));
                }
            }
        }
        mouse_dx_ = x - mouse_x_;
        mouse_dy_ = y - mouse_y_;
        mouse_x_ = x;
        mouse_y_ = y;
    }
    void on_mouse_button(int button, bool pressed) {
        if (button >= 0 && button < static_cast<int>(mouse_buttons_.size())) {
            mouse_buttons_[static_cast<size_t>(button)] = pressed;
        }
    }

private:
    static constexpr size_t kVkCount = 256;

    static uint32_t vk_for(Key key) {
        switch (key) {
            case Key::esc: return VK_ESCAPE;
            case Key::m: return 'M';
            case Key::s: return 'S';
            case Key::q: return 'Q';
            case Key::n: return 'N';
            case Key::p: return 'P';
            case Key::c: return 'C';
            case Key::one: return '1';
            case Key::two: return '2';
            case Key::up: return VK_UP;
            case Key::down: return VK_DOWN;
            case Key::left: return VK_LEFT;
            case Key::right: return VK_RIGHT;
            case Key::space: return VK_SPACE;
            case Key::enter: return VK_RETURN;
            case Key::ctrl: return VK_CONTROL;
            default: return 0;
        }
    }

    static bool lookup(const std::array<bool, kVkCount>& table, uint32_t vk) {
        return vk < table.size() && table[vk];
    }

    std::vector<std::uint8_t> typed_;
    std::array<bool, kVkCount> pressed_{};
    std::array<bool, kVkCount> released_{};
    std::array<bool, kVkCount> held_{};
    int mouse_x_ = 0;
    int mouse_y_ = 0;
    int mouse_dx_ = 0;
    int mouse_dy_ = 0;
    std::array<bool, 8> mouse_buttons_{};
    HWND hwnd_ = nullptr;
    int logical_width_ = 0;
    int logical_height_ = 0;
};

// ---------------------------------------------------------------------------
// Audio: waveOut (WINMM) with thread mixer, as in the original game.
// Formato fixo do MSF: 22050 Hz, mono, PCM unsigned 8-bit.
// ---------------------------------------------------------------------------
class Win32Audio : public poolup::platform::Audio {
public:
    Win32Audio() { start(); }

    ~Win32Audio() override { stop(); }

    int play_sound(std::span<const std::uint8_t> pcm, int sample_rate) override {
        if (!device_ || pcm.empty() || sample_rate != kSampleRate) return -1;
        std::lock_guard<std::mutex> lock(mutex_);
        Sound sound;
        sound.id = next_id_++;
        sound.pcm.assign(pcm.begin(), pcm.end());
        sound.volume = 1.0f;
        sounds_.push_back(std::move(sound));
        return sounds_.back().id;
    }

    void stop_sound(int handle) override {
        std::lock_guard<std::mutex> lock(mutex_);
        std::erase_if(sounds_, [handle](const Sound& s) { return s.id == handle; });
    }

    bool play_music(std::span<const std::uint8_t> pcm, int sample_rate,
                    bool loop) override {
        if (!device_ || pcm.empty() || sample_rate != kSampleRate) return false;
        std::lock_guard<std::mutex> lock(mutex_);
        music_.assign(pcm.begin(), pcm.end());
        music_position_ = 0;
        music_loop_ = loop;
        music_on_ = true;
        return true;
    }

    void stop_music() override {
        std::lock_guard<std::mutex> lock(mutex_);
        music_on_ = false;
        music_.clear();
        music_position_ = 0;
    }

    void set_music_volume(float volume) override {
        std::lock_guard<std::mutex> lock(mutex_);
        music_volume_ = clamp01(volume);
    }
    void set_sfx_volume(float volume) override {
        std::lock_guard<std::mutex> lock(mutex_);
        sfx_volume_ = clamp01(volume);
    }
    void set_master_volume(float volume) override {
        std::lock_guard<std::mutex> lock(mutex_);
        master_volume_ = clamp01(volume);
    }

    void update() override {}

private:
    static constexpr int kSampleRate = 22050;
    static constexpr int kBuffers = 4;
    static constexpr int kBufferSamples = 2048;

    struct Sound {
        int id = 0;
        std::vector<std::uint8_t> pcm;
        size_t position = 0;
        bool loop = false;
        float volume = 1.0f;
    };

    static float clamp01(float v) {
        return std::max(0.0f, std::min(1.0f, v));
    }

    bool start() {
        WAVEFORMATEX format{};
        format.wFormatTag = WAVE_FORMAT_PCM;
        format.nChannels = 1;
        format.nSamplesPerSec = kSampleRate;
        format.wBitsPerSample = 8;
        format.nBlockAlign = 1;
        format.nAvgBytesPerSec = kSampleRate;

        done_event_ = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        if (!done_event_) return false;

        if (waveOutOpen(&device_, WAVE_MAPPER, &format,
                        reinterpret_cast<DWORD_PTR>(done_event_), 0,
                        CALLBACK_EVENT) != MMSYSERR_NOERROR) {
            CloseHandle(done_event_);
            done_event_ = nullptr;
            device_ = nullptr;
            return false;
        }

        for (int i = 0; i < kBuffers; ++i) {
            buffers_[i].assign(kBufferSamples, 128);
            headers_[i] = {};
            headers_[i].lpData =
                reinterpret_cast<LPSTR>(buffers_[i].data());
            headers_[i].dwBufferLength = kBufferSamples;
            waveOutPrepareHeader(device_, &headers_[i], sizeof(WAVEHDR));
        }

        running_.store(true);
        thread_ = std::thread([this] { thread_main(); });
        return true;
    }

    void stop() {
        running_.store(false);
        if (done_event_) SetEvent(done_event_);
        if (thread_.joinable()) thread_.join();

        if (device_) {
            waveOutReset(device_);
            for (int i = 0; i < kBuffers; ++i) {
                waveOutUnprepareHeader(device_, &headers_[i],
                                       sizeof(WAVEHDR));
            }
            waveOutClose(device_);
            device_ = nullptr;
        }
        if (done_event_) {
            CloseHandle(done_event_);
            done_event_ = nullptr;
        }
    }

    void thread_main() {
        while (running_.load()) {
            WaitForSingleObject(done_event_, 50);

            for (int i = 0; i < kBuffers && running_.load(); ++i) {
                if (headers_[i].dwFlags & WHDR_INQUEUE) continue;

                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    mix_into(buffers_[i].data(), kBufferSamples);
                }
                headers_[i].dwFlags &= ~WHDR_DONE;
                waveOutWrite(device_, &headers_[i], sizeof(WAVEHDR));
            }
        }
    }

    void mix_into(std::uint8_t* out, size_t count) {
        // Accumulates in float to allow independent volumes per source.
        std::vector<float> mix(count, 0.0f);
        bool any = false;

        if (music_on_ && !music_.empty()) {
            const float gain = music_volume_ * master_volume_ / 128.0f;
            for (size_t i = 0; i < count; ++i) {
                if (music_position_ >= music_.size()) {
                    if (!music_loop_) {
                        music_on_ = false;
                        break;
                    }
                    music_position_ = 0;
                }
                mix[i] += (static_cast<float>(music_[music_position_]) - 128.0f) *
                          gain;
                ++music_position_;
                any = true;
            }
        }

        const float sfx_gain = sfx_volume_ * master_volume_ / 128.0f;
        for (size_t s = 0; s < sounds_.size();) {
            Sound& sound = sounds_[s];
            if (sound.position >= sound.pcm.size()) {
                if (!sound.loop) {
                    sounds_.erase(sounds_.begin() + static_cast<std::ptrdiff_t>(s));
                    continue;
                }
                sound.position = 0;
            }
            for (size_t i = 0; i < count && sound.position < sound.pcm.size();
                 ++i) {
                mix[i] += (static_cast<float>(sound.pcm[sound.position]) - 128.0f) *
                          (sfx_gain * sound.volume);
                ++sound.position;
                any = true;
            }
            ++s;
        }

        for (size_t i = 0; i < count; ++i) {
            if (!any) {
                out[i] = 128;
                continue;
            }
            const float value = 128.0f + mix[i];
            out[i] = static_cast<std::uint8_t>(
                std::clamp(value, 0.0f, 255.0f));
        }
    }

    HWAVEOUT device_ = nullptr;
    HANDLE done_event_ = nullptr;
    WAVEHDR headers_[kBuffers]{};
    std::vector<std::uint8_t> buffers_[kBuffers];
    std::thread thread_;
    std::atomic<bool> running_{false};

    std::mutex mutex_;
    std::vector<std::uint8_t> music_;
    size_t music_position_ = 0;
    bool music_on_ = false;
    bool music_loop_ = true;
    float music_volume_ = 1.0f;
    float sfx_volume_ = 1.0f;
    float master_volume_ = 1.0f;
    std::vector<Sound> sounds_;
    int next_id_ = 1;
};

class Win32Clock : public poolup::platform::Clock {
public:
    Win32Clock() {
        QueryPerformanceFrequency(&freq_);
        QueryPerformanceCounter(&start_);
        last_ = start_;
    }

    [[nodiscard]] float delta_time() override {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        float dt = static_cast<float>(now.QuadPart - last_.QuadPart) /
                   static_cast<float>(freq_.QuadPart);
        last_ = now;
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.25f) dt = 0.25f;
        return dt;
    }

    [[nodiscard]] uint64_t now_ms() override {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        return static_cast<uint64_t>(
            (now.QuadPart - start_.QuadPart) * 1000 / freq_.QuadPart);
    }

private:
    LARGE_INTEGER freq_{};
    LARGE_INTEGER start_{};
    LARGE_INTEGER last_{};
};

// Keys under "poolemup.ini/" are sections of the original's poolemup.ini in
// the working directory (0x409e80 opens the relative path). The value of such
// a key is the section body as "Key=Value" lines.
class Win32Storage : public poolup::platform::Storage {
public:
    Win32Storage(std::vector<std::uint8_t> msf, std::vector<std::uint8_t> exe)
        : msf_(std::move(msf)), exe_(std::move(exe)) {}

    [[nodiscard]] std::vector<std::uint8_t> read(std::string_view name) override {
        if (name == "game/PoolEmUp.MSF") return msf_;
        if (name == "game/Pool 'm Up.exe") return exe_;
        const auto section = section_of(name);
        if (!section) return {};
        const std::string text = read_section(read_ini(), *section);
        return std::vector<std::uint8_t>(text.begin(), text.end());
    }

    void write(std::string_view name,
               std::span<const std::uint8_t> data) override {
        const auto section = section_of(name);
        if (!section) return;
        std::string ini = read_ini();
        replace_section(ini, *section,
                        std::string(reinterpret_cast<const char*>(data.data()),
                                    data.size()));
        write_ini(ini);
    }

    [[nodiscard]] bool exists(std::string_view name) override {
        if (name == "game/PoolEmUp.MSF") return !msf_.empty();
        if (name == "game/Pool 'm Up.exe") return !exe_.empty();
        const auto section = section_of(name);
        if (!section) return false;
        return read_ini().find("[" + *section + "]") != std::string::npos;
    }

    void remove(std::string_view name) override {
        const auto section = section_of(name);
        if (!section) return;
        std::string ini = read_ini();
        replace_section(ini, *section, "");
        write_ini(ini);
    }

private:
    static constexpr const char* kIniPath = "poolemup.ini";
    static constexpr std::string_view kIniPrefix = "poolemup.ini/";

    static std::optional<std::string> section_of(std::string_view name) {
        if (!name.starts_with(kIniPrefix)) return std::nullopt;
        return std::string(name.substr(kIniPrefix.size()));
    }

    static std::string read_ini() {
        std::ifstream in(kIniPath, std::ios::binary);
        if (!in) return {};
        return std::string(std::istreambuf_iterator<char>(in),
                          std::istreambuf_iterator<char>());
    }

    static void write_ini(const std::string& ini) {
        std::ofstream out(kIniPath, std::ios::binary | std::ios::trunc);
        out.write(ini.data(), static_cast<std::streamsize>(ini.size()));
    }

    static bool is_section(const std::string& line, const std::string& section) {
        return line.size() >= 2 && line.front() == '[' && line.back() == ']' &&
               line.compare(1, line.size() - 2, section) == 0;
    }

    // Body of [section] as stored ("Key=Value" lines, CR removed).
    static std::string read_section(const std::string& ini,
                                    const std::string& section) {
        std::string out;
        bool inside = false;
        std::size_t pos = 0;
        while (pos < ini.size()) {
            std::size_t end = ini.find('\n', pos);
            if (end == std::string::npos) end = ini.size();
            std::string line = ini.substr(pos, end - pos);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty() && line.front() == '[') {
                inside = is_section(line, section);
            } else if (inside && line.find('=') != std::string::npos) {
                out += line;
                out += "\r\n";
            }
            pos = end + 1;
        }
        return out;
    }

    // Replaces the body of [section] (or removes it when text is empty),
    // keeping the other sections.
    static void replace_section(std::string& ini, const std::string& section,
                                const std::string& text) {
        std::string out;
        bool inside = false;
        std::size_t pos = 0;
        while (pos < ini.size()) {
            std::size_t end = ini.find('\n', pos);
            if (end == std::string::npos) end = ini.size();
            std::string line = ini.substr(pos, end - pos);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty() && line.front() == '[') {
                inside = is_section(line, section);
                if (inside) {
                    pos = end + 1;
                    continue;
                }
            }
            if (!inside) {
                out += line;
                out += "\r\n";
            }
            pos = end + 1;
        }
        if (!text.empty()) {
            out += "[";
            out += section;
            out += "]\r\n";
            std::size_t start = 0;
            while (start < text.size()) {
                std::size_t line_end = text.find('\n', start);
                if (line_end == std::string::npos) line_end = text.size();
                std::string line = text.substr(start, line_end - start);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (!line.empty()) {
                    out += line;
                    out += "\r\n";
                }
                start = line_end + 1;
            }
        }
        ini = out;
    }

    std::vector<std::uint8_t> msf_;
    std::vector<std::uint8_t> exe_;
};

// Cursor over the client area. The original passes monochrome cursor
// resources to SetCursor (0x42df80); the same AND/XOR planes are rebuilt
// here with CreateCursor. nullptr selects IDC_ARROW.
class Win32Cursor : public poolup::platform::Cursor {
public:
    Win32Cursor(HINSTANCE instance, HWND hwnd)
        : instance_(instance), hwnd_(hwnd), arrow_(LoadCursor(nullptr, IDC_ARROW)) {}
    ~Win32Cursor() override {
        if (created_) DestroyCursor(created_);
    }

    void set_cursor(const poolup::platform::CursorImage* image) override {
        HCURSOR next = image ? create(*image) : nullptr;
        current_ = next ? next : arrow_;
        if (pointer_inside()) SetCursor(current_);
        if (created_ && created_ != next) DestroyCursor(created_);
        created_ = next;
    }

    [[nodiscard]] HCURSOR handle() const { return current_ ? current_ : arrow_; }

private:
    [[nodiscard]] bool pointer_inside() const {
        POINT p{};
        RECT r{};
        if (!GetCursorPos(&p) || !ScreenToClient(hwnd_, &p) || !GetClientRect(hwnd_, &r)) {
            return false;
        }
        return PtInRect(&r, p) != FALSE;
    }

    // Only pure black, pure white and transparent pixels map to the
    // monochrome planes; anything else is refused.
    HCURSOR create(const poolup::platform::CursorImage& image) const {
        if (image.width <= 0 || image.height <= 0) return nullptr;
        const int stride = ((image.width + 15) / 16) * 2;  // WORD-aligned rows
        std::vector<BYTE> and_plane(static_cast<std::size_t>(stride) * image.height, 0);
        std::vector<BYTE> xor_plane(and_plane.size(), 0);
        for (int y = 0; y < image.height; ++y) {
            for (int x = 0; x < image.width; ++x) {
                const std::uint8_t* p =
                    image.rgba.data() + (static_cast<std::size_t>(y) * image.width + x) * 4;
                const std::size_t byte = static_cast<std::size_t>(y) * stride + x / 8;
                const BYTE bit = static_cast<BYTE>(0x80 >> (x % 8));
                if (p[3] == 0) {
                    and_plane[byte] |= bit;
                } else if (p[0] == 255 && p[1] == 255 && p[2] == 255) {
                    xor_plane[byte] |= bit;
                } else if (p[0] != 0 || p[1] != 0 || p[2] != 0) {
                    return nullptr;
                }
            }
        }
        return CreateCursor(instance_, image.hot_x, image.hot_y, image.width,
                            image.height, and_plane.data(), xor_plane.data());
    }

    HINSTANCE instance_;
    HWND hwnd_;
    HCURSOR arrow_;
    HCURSOR current_ = nullptr;
    HCURSOR created_ = nullptr;
};

// The executable that sits one level above Media/ when a plain MSF was
// selected. Only its resources are read; it is never run.
std::vector<std::uint8_t> find_executable_near(const std::filesystem::path& msf) {
    const auto candidate = msf.parent_path().parent_path() / "Pool 'm Up.exe";
    std::error_code ec;
    if (!std::filesystem::is_regular_file(candidate, ec)) return {};
    std::ifstream input(candidate, std::ios::binary | std::ios::ate);
    const std::streamoff size = input.tellg();
    if (size <= 0 || size > 64 * 1024 * 1024) return {};
    std::vector<std::byte> bytes(static_cast<std::size_t>(size));
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(bytes.data()), size)) return {};
    auto checked = poolup::import::load_runtime_executable(std::move(bytes));
    const auto* data = reinterpret_cast<const std::uint8_t*>(checked.data.data());
    return {data, data + checked.data.size()};
}

std::filesystem::path find_local_msf() {
    std::vector<std::filesystem::path> candidates;
    if (const wchar_t* env = _wgetenv(L"POOLUP_GAME_DIR")) {
        const std::filesystem::path dir(env);
        candidates.push_back(dir / "Media" / "PoolEmUp.MSF");
        candidates.push_back(dir / "PoolEmUp.MSF");
    }

    std::array<wchar_t, 32768> executable{};
    const DWORD length = GetModuleFileNameW(nullptr, executable.data(), executable.size());
    if (length > 0 && length < executable.size()) {
        const auto directory = std::filesystem::path(executable.data()).parent_path();
        const auto local_msf = std::filesystem::path("Pool 'm Up") / "Media" / "PoolEmUp.MSF";
        candidates.push_back(directory / local_msf);
        candidates.push_back(directory / ".." / local_msf);
        candidates.push_back(directory / ".." / ".." / local_msf);
    }
    for (const auto& candidate : candidates) {
        std::error_code ec;
        if (std::filesystem::is_regular_file(candidate, ec)) return candidate;
    }
    return {};
}

std::filesystem::path select_game_file() {
    std::array<wchar_t, 32768> path{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.lpstrFile = path.data();
    dialog.nMaxFile = path.size();
    dialog.lpstrTitle = L"Open game data";
    dialog.lpstrFilter = L"Game data (*.msf;*.zip)\0*.msf;*.zip\0All files (*.*)\0*.*\0";
    dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&dialog)) return std::filesystem::path(path.data());
    return {};
}

poolup::import::RuntimeMsf read_game_file(const std::filesystem::path& path) {
    constexpr std::streamoff max_file_size = 256 * 1024 * 1024;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        return {{}, "The selected path is not a readable file."};
    }
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const std::streamoff size = input.tellg();
    if (size <= 0 || size > max_file_size) {
        return {{}, "Select a readable game data file between 1 byte and 256 MiB."};
    }
    std::vector<std::byte> bytes(static_cast<std::size_t>(size));
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(bytes.data()), size)) {
        return {{}, "The selected file could not be read."};
    }
    return poolup::import::load_runtime_msf(std::move(bytes));
}

class Win32Logger : public poolup::platform::Logger {
public:
    Win32Logger() {
        if (const char* path = std::getenv("POOLUP_LOG")) {
            log_path_ = path;
        }
    }

    void log(std::string_view m) override { write("", m); }
    void warn(std::string_view m) override { write("[WARN] ", m); }
    void error(std::string_view m) override { write("[ERROR] ", m); }

private:
    void write(std::string_view prefix, std::string_view message) {
        const std::string line =
            std::string(prefix) + std::string(message) + "\n";
        OutputDebugStringA(line.c_str());
        if (!log_path_.empty()) {
            std::ofstream out(log_path_, std::ios::app);
            if (out) out << line;
        }
    }

    std::string log_path_;
};

struct WindowContext {
    Win32Input* input = nullptr;
    Win32Cursor* cursor = nullptr;
};

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    auto* ctx = reinterpret_cast<WindowContext*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));

    switch (msg) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lparam) == HTCLIENT && ctx && ctx->cursor) {
                SetCursor(ctx->cursor->handle());
                return TRUE;
            }
            return DefWindowProc(hwnd, msg, wparam, lparam);
        case WM_KEYDOWN:
            if (ctx && ctx->input) ctx->input->on_key_down(static_cast<uint32_t>(wparam));
            return 0;
        case WM_CHAR:
            if (ctx && ctx->input) ctx->input->on_char(static_cast<uint32_t>(wparam));
            return 0;
        case WM_KEYUP:
            if (ctx && ctx->input) ctx->input->on_key_up(static_cast<uint32_t>(wparam));
            return 0;
        case WM_MOUSEMOVE:
            if (ctx && ctx->input) {
                ctx->input->on_mouse_move(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
            }
            return 0;
        case WM_LBUTTONDOWN:
            if (ctx && ctx->input) ctx->input->on_mouse_button(0, true);
            return 0;
        case WM_LBUTTONUP:
            if (ctx && ctx->input) ctx->input->on_mouse_button(0, false);
            return 0;
        case WM_RBUTTONDOWN:
            if (ctx && ctx->input) ctx->input->on_mouse_button(1, true);
            return 0;
        case WM_RBUTTONUP:
            if (ctx && ctx->input) ctx->input->on_mouse_button(1, false);
            return 0;
        default:
            return DefWindowProc(hwnd, msg, wparam, lparam);
    }
}

} // namespace

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    auto logger = std::make_unique<Win32Logger>();
    const auto report_error = [&logger](const std::string& message) {
        logger->error(message);
        MessageBoxA(nullptr, message.c_str(), "Game data", MB_OK | MB_ICONERROR);
        return 1;
    };
    int argc = 0;
    auto* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return report_error("The startup arguments could not be read.");
    std::filesystem::path game_path;
    if (argc == 2) game_path = argv[1];
    LocalFree(argv);
    if (argc > 2 || (argc == 2 && game_path.empty())) {
        return report_error("Pass one file path to poolup_cli.exe, or launch it without arguments.");
    }
    if (argc == 1) {
        game_path = find_local_msf();
        if (game_path.empty()) {
            game_path = select_game_file();
            if (game_path.empty()) {
                if (CommDlgExtendedError() != 0) {
                    return report_error("The file picker could not be opened.");
                }
                return 0;
            }
        }
    }
    auto game_data = read_game_file(game_path);
    if (game_data.data.empty()) return report_error(game_data.error_message);
    logger->log("Game data validated.");
    const auto* msf_bytes = reinterpret_cast<const std::uint8_t*>(game_data.data.data());
    std::vector<std::uint8_t> exe_bytes;
    if (!game_data.executable.empty()) {
        const auto* exe = reinterpret_cast<const std::uint8_t*>(game_data.executable.data());
        exe_bytes.assign(exe, exe + game_data.executable.size());
    } else {
        exe_bytes = find_executable_near(game_path);
    }
    if (exe_bytes.empty()) {
        logger->warn("Pool 'm Up.exe not found next to the game data; default cursor in use.");
    }
    auto storage = std::make_unique<Win32Storage>(
        std::vector<std::uint8_t>(msf_bytes, msf_bytes + game_data.data.size()),
        std::move(exe_bytes));

    const int width = 640;
    const int height = 480;

    WNDCLASSEX wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = "PoolUpWindowClass";
    if (!RegisterClassEx(&wc)) return 1;

    RECT rect{0, 0, width, height};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);

    HWND hwnd = CreateWindowEx(
        0, "PoolUpWindowClass", "Pool 'm Up Port", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) return 1;

    auto input = std::make_unique<Win32Input>(hwnd, width, height);
    auto framebuffer = std::make_unique<Win32Framebuffer>(hwnd, width, height);
    auto audio = std::make_unique<Win32Audio>();
    auto clock = std::make_unique<Win32Clock>();

    auto cursor = std::make_unique<Win32Cursor>(hInstance, hwnd);
    WindowContext ctx{input.get(), cursor.get()};
    SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&ctx));

    poolup::platform::HostInterfaces host;
    host.input = std::move(input);
    host.framebuffer = std::move(framebuffer);
    host.audio = std::move(audio);
    host.clock = std::move(clock);
    host.storage = std::move(storage);
    host.logger = std::move(logger);
    host.cursor = std::move(cursor);

    auto* input_ptr = static_cast<Win32Input*>(host.input.get());

    auto game = poolup::game::create_game_core();
    auto init_result = game->init(host);
    if (!init_result.success) {
        host.logger->error(init_result.error_message);
        return 1;
    }
    game->start_intro();  // the original opens screen 0x2007 first

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {};
    bool running = true;
    while (running) {
        input_ptr->begin_frame();

        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (!running) break;

        const float dt = host.clock->delta_time();
        game->update(dt);
        game->handle_input();
        if (!game->state().running) {
            running = false;
            break;
        }
        game->render();
        host.framebuffer->present();
        host.audio->update();
    }

    game->shutdown();
    return 0;
}
