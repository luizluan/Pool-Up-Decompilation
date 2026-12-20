#ifndef POOLUP_RESOURCES_DECODE_AUDIO_DECODER_H
#define POOLUP_RESOURCES_DECODE_AUDIO_DECODER_H

#include <poolup/resources/audio_decoder.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace poolup::resources::audio::internal {

// Read u32 little-endian.
[[nodiscard]] uint32_t read_u32(std::span<const std::byte> data, size_t offset);

} // namespace poolup::resources::audio::internal

#endif // POOLUP_RESOURCES_DECODE_AUDIO_DECODER_H
