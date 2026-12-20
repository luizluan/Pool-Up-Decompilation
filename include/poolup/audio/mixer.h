#ifndef POOLUP_AUDIO_MIXER_H
#define POOLUP_AUDIO_MIXER_H

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace poolup::audio {

class Mixer {
public:
    explicit Mixer(int sample_rate = 22050, int max_channels = 16);

    void set_master_volume(float volume);
    void set_music_volume(float volume);
    void set_sfx_volume(float volume);

    bool toggle_music();
    bool toggle_sfx();
    [[nodiscard]] bool is_music_enabled() const { return music_enabled_; }
    [[nodiscard]] bool is_sfx_enabled() const { return sfx_enabled_; }

    bool play_music(std::span<const std::uint8_t> pcm_data, bool loop = true);
    void stop_music();
    [[nodiscard]] bool is_music_playing() const { return playing_music_; }

    int play_sound(std::span<const std::uint8_t> pcm_data, bool loop = false, float volume = 1.0f);
    void stop_sound(int sound_id);
    void stop_all_sounds();

    void update(float dt);

    [[nodiscard]] float get_effective_music_volume() const;
    [[nodiscard]] float get_effective_sfx_volume() const;
    [[nodiscard]] int get_active_sound_count() const;
    [[nodiscard]] int sample_rate() const { return sample_rate_; }

private:
    int sample_rate_;
    int max_channels_;

    float master_volume_ = 1.0f;
    float music_volume_ = 1.0f;
    float sfx_volume_ = 1.0f;

    bool music_enabled_ = true;
    bool sfx_enabled_ = true;
    bool playing_music_ = false;
    std::vector<std::uint8_t> music_pcm_;

    struct ActiveSound {
        int id = 0;
        std::vector<std::uint8_t> pcm;
        bool loop = false;
        float volume = 1.0f;
        size_t position = 0;
    };
    std::vector<ActiveSound> active_sounds_;
    int next_sound_id_ = 0;
};

} // namespace poolup::audio

#endif // POOLUP_AUDIO_MIXER_H
