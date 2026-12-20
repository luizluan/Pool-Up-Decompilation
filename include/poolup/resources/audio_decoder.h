#ifndef POOLUP_RESOURCES_AUDIO_DECODER_H
#define POOLUP_RESOURCES_AUDIO_DECODER_H

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace poolup::resources::audio {

// Result of RWAV audio decoding.
struct DecodedAudio {
    int sample_rate = 22050;     //  Rate confirmed by original executable mixer
    int channels = 1;            // Mono
    int bits_per_sample = 8;     // PCM unsigned 8-bit
    std::vector<std::uint8_t> pcm; //  Gross PCM data
};

// Audio decoding errors.
enum class AudioError : uint8_t {
    ok = 0,
    truncated = 1,
    bad_header = 2,
    size_mismatch = 3,
};

// Decodes an RWAV block (31 bytes header + PCM 8-bit unsigned mono).
// `sample_rate` overwrites the standard rate (22050 Hz confirmed in the original mixer).
[[nodiscard]] AudioError decode_rwav(std::span<const std::byte> data,
                                     int sample_rate,
                                     DecodedAudio& out);

} // namespace poolup::resources::audio

#endif // POOLUP_RESOURCES_AUDIO_DECODER_H
