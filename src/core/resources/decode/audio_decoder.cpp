#include <poolup/resources/audio_decoder.h>

#include <cstring>

namespace poolup::resources::audio {
namespace {

uint32_t read_u32_impl(const std::byte* p) noexcept {
    uint32_t v = 0;
    std::memcpy(&v, p, 4);
    return v;
}

} // namespace

namespace internal {

uint32_t read_u32(std::span<const std::byte> data, size_t offset) {
    if (offset + 4 > data.size()) return 0;
    return read_u32_impl(reinterpret_cast<const std::byte*>(data.data() + offset));
}

} // namespace internal

AudioError decode_rwav(std::span<const std::byte> data,
                       int sample_rate,
                       DecodedAudio& out) {
    out = DecodedAudio{};
    out.sample_rate = sample_rate;

    if (data.size() < 31) {
        return AudioError::truncated;
    }

    // RWAV Header (31 bytes):
    // The u32 on offset 6 declares the exact amount of PCM bytes.
    uint32_t declared_pcm_size = internal::read_u32(data, 6);

    const std::byte* pcm_data = data.data() + 31;
    size_t available_pcm = data.size() - 31;

    if (declared_pcm_size != static_cast<uint32_t>(available_pcm)) {
        return AudioError::size_mismatch;
    }

    out.channels = 1;
    out.bits_per_sample = 8;
    out.pcm.resize(available_pcm);
    if (available_pcm > 0) {
        std::memcpy(out.pcm.data(), pcm_data, available_pcm);
    }

    return AudioError::ok;
}

} // namespace poolup::resources::audio
