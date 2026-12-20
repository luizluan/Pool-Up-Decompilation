#include <poolup/audio/mixer.h>
#include <algorithm>

namespace poolup::audio {

Mixer::Mixer(int sample_rate, int max_channels)
    : sample_rate_(sample_rate), max_channels_(max_channels) {}

void Mixer::set_master_volume(float volume) {
    master_volume_ = std::max(0.0f, std::min(1.0f, volume));
}

void Mixer::set_music_volume(float volume) {
    music_volume_ = std::max(0.0f, std::min(1.0f, volume));
}

void Mixer::set_sfx_volume(float volume) {
    sfx_volume_ = std::max(0.0f, std::min(1.0f, volume));
}

bool Mixer::toggle_music() {
    music_enabled_ = !music_enabled_;
    if (!music_enabled_) stop_music();
    return music_enabled_;
}

bool Mixer::toggle_sfx() {
    sfx_enabled_ = !sfx_enabled_;
    return sfx_enabled_;
}

bool Mixer::play_music(std::span<const std::uint8_t> pcm_data, bool loop) {
    if (!music_enabled_) return false;
    stop_music();
    playing_music_ = true;
    music_pcm_ = std::vector<std::uint8_t>(pcm_data.begin(), pcm_data.end());
    (void)loop;
    return true;
}

void Mixer::stop_music() {
    playing_music_ = false;
    music_pcm_.clear();
}

int Mixer::play_sound(std::span<const std::uint8_t> pcm_data, bool loop, float volume) {
    if (!sfx_enabled_) return -1;
    if (static_cast<int>(active_sounds_.size()) >= max_channels_) return -1;

    ActiveSound sound;
    sound.id = next_sound_id_++;
    sound.pcm = std::vector<std::uint8_t>(pcm_data.begin(), pcm_data.end());
    sound.loop = loop;
    sound.volume = std::max(0.0f, std::min(1.0f, volume));
    sound.position = 0;

    active_sounds_.push_back(sound);
    return sound.id;
}

void Mixer::stop_sound(int sound_id) {
    active_sounds_.erase(
        std::remove_if(active_sounds_.begin(), active_sounds_.end(),
                       [sound_id](const ActiveSound& s) { return s.id == sound_id; }),
        active_sounds_.end());
}

void Mixer::stop_all_sounds() {
    active_sounds_.clear();
}

void Mixer::update(float dt) {
    std::vector<ActiveSound> active;
    for (auto& sound : active_sounds_) {
        sound.position += static_cast<size_t>(dt * sample_rate_);
        if (sound.position >= sound.pcm.size()) {
            if (sound.loop) {
                sound.position = 0;
                active.push_back(sound);
            }
        } else {
            active.push_back(sound);
        }
    }
    active_sounds_ = std::move(active);
}

float Mixer::get_effective_music_volume() const {
    return music_enabled_ ? (master_volume_ * music_volume_) : 0.0f;
}

float Mixer::get_effective_sfx_volume() const {
    return sfx_enabled_ ? (master_volume_ * sfx_volume_) : 0.0f;
}

int Mixer::get_active_sound_count() const {
    return static_cast<int>(active_sounds_.size());
}

} // namespace poolup::audio
