#include <poolup/import/setup_extractor.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace poolup::import::setup {
namespace {

uint16_t read_u16_impl(const std::byte* p) noexcept {
    uint16_t v = 0;
    std::memcpy(&v, p, 2);
    return v;
}

uint32_t read_u32_impl(const std::byte* p) noexcept {
    uint32_t v = 0;
    std::memcpy(&v, p, 4);
    return v;
}

} // namespace

namespace internal {

uint16_t read_u16(std::span<const std::byte> data, size_t offset) {
    if (offset + 2 > data.size()) return 0;
    return read_u16_impl(reinterpret_cast<const std::byte*>(data.data() + offset));
}

uint32_t read_u32(std::span<const std::byte> data, size_t offset) {
    if (offset + 4 > data.size()) return 0;
    return read_u32_impl(reinterpret_cast<const std::byte*>(data.data() + offset));
}

std::optional<size_t> find_signature(
    std::span<const std::byte> data,
    std::span<const std::byte> signature) {
    if (signature.empty() || signature.size() > data.size()) return std::nullopt;

    for (size_t i = 0; i <= data.size() - signature.size(); ++i) {
        bool match = true;
        for (size_t j = 0; j < signature.size(); ++j) {
            if (data[i + j] != signature[j]) {
                match = false;
                break;
            }
        }
        if (match) return i;
    }
    return std::nullopt;
}

bool is_pe_executable(std::span<const std::byte> data) {
    if (data.size() < 2) return false;
    return data[0] == std::byte{'M'} && data[1] == std::byte{'Z'};
}

} // namespace internal

// Known installer signatures (for detection only, never run).
struct KnownSetupSignature {
    std::span<const std::byte> signature;
    std::string format_name;
    uint32_t confidence;
};

// Convert literal string to byte span for comparison.
template <size_t N>
std::vector<std::byte> as_bytes_span(const char (&literal)[N]) {
    const auto* p = reinterpret_cast<const std::byte*>(literal);
    return std::vector<std::byte>(p, p + (N - 1));
}

SetupFormat detect_setup_format(std::span<const std::byte> data) {
    SetupFormat result;
    result.is_setup = false;
    result.confidence = 0;

    if (data.size() < 16) {
        return result;
    }

    // 1. Self-extractable ZIP (SFX): Starts with ZIP PK\x03\x04 or MZ + internal ZIP signature.
    if (data.size() >= 4 &&
        data[0] == std::byte{'P'} && data[1] == std::byte{'K'} &&
        data[2] == std::byte{'\x03'} && data[3] == std::byte{'\x04'}) {
        result.is_setup = true;
        result.format_name = "zip-self-extracting";
        result.confidence = 90;
        result.signature = as_bytes_span("PK\x03\x04");
        return result;
    }

    // 2. Traditional InstallShield: Starts with "ISEX" or "IIS" or specific signature.
    if (data.size() >= 4 &&
        data[0] == std::byte{'I'} && data[1] == std::byte{'S'} &&
        data[2] == std::byte{'E'} && data[3] == std::byte{'X'}) {
        result.is_setup = true;
        result.format_name = "installshield";
        result.confidence = 85;
        result.signature = as_bytes_span("ISEX");
        return result;
    }

    // 3. Inno Setup: Starts with "Inno Setup" or specific signature.
    if (data.size() >= 10 &&
        data[0] == std::byte{'I'} && data[1] == std::byte{'n'} &&
        data[2] == std::byte{'n'} && data[3] == std::byte{'o'} &&
        data[4] == std::byte{' '} && data[5] == std::byte{'S'} &&
        data[6] == std::byte{'e'} && data[7] == std::byte{'t'} &&
        data[8] == std::byte{'u'} && data[9] == std::byte{'p'}) {
        result.is_setup = true;
        result.format_name = "inno-setup";
        result.confidence = 85;
        result.signature = as_bytes_span("Inno Setup");
        return result;
    }

    // 4. NSIS (Nullsoft Scriptable Install System): starts with "NSIS".
    if (data.size() >= 4 &&
        data[0] == std::byte{'N'} && data[1] == std::byte{'S'} &&
        data[2] == std::byte{'I'} && data[3] == std::byte{'S'}) {
        result.is_setup = true;
        result.format_name = "nsis";
        result.confidence = 85;
        result.signature = as_bytes_span("NSIS");
        return result;
    }

    // 5. PE Executable that can be a custom setup (e.g. 1998 installer).
    if (internal::is_pe_executable(data)) {
        // Find suggestive setup strings in the first bytes.
        std::string_view header(reinterpret_cast<const char*>(data.data()),
                                std::min<size_t>(data.size(), 256));
        if (header.find("Setup") != std::string::npos ||
            header.find("setup") != std::string::npos ||
            header.find("Install") != std::string::npos ||
            header.find("PoolEmUp") != std::string::npos ||
            header.find("PoolEm") != std::string::npos) {
            result.is_setup = true;
            result.format_name = "pe-custom-setup";
            result.confidence = 60;
            result.signature.assign(data.data(), data.data() + 2);
            return result;
        }

        // Any PE can be a setup; low confidence for manual investigation.
        result.is_setup = true;
        result.format_name = "pe-unknown-setup";
        result.confidence = 30;
        result.signature.assign(data.data(), data.data() + 2);
        return result;
    }

    return result;
}

SetupExtraction extract_setup_payload(std::span<const std::byte> data,
                                      const SetupFormat& format) {
    SetupExtraction result;

    if (!format.is_setup) {
        result.error_message = " Not a recognized setup format";
        return result;
    }

    // Strategy by known format.
    if (format.format_name == "zip-self-extracting") {
        // For SFX ZIP, try to find and extract Pool 'm Up.exe and Media/PoolEmUp.MSF
        // from the internal ZIP structure.
        // This will be fully implemented when the ZIP reader has deflate support.
        result.error_message =
            " Self-extractable ZIP extraction requires deflate support (not yet implemented)";
        return result;
    }

    if (format.format_name == "installshield") {
        result.error_message = " InstallShield requires specific parser (not implemented)";
        return result;
    }

    if (format.format_name == "inno-setup") {
        result.error_message = "Inno Setup requires specific parser (not implemented)";
        return result;
    }

    if (format.format_name == "nsis") {
        result.error_message = "NSIS requires specific parser (not implemented)";
        return result;
    }

    if (format.format_name == "pe-custom-setup" ||
        format.format_name == "pe-unknown-setup") {
        // For customized PE, the strategy is to look for built-in features
        // (Pool 'm Up.exe and Media/PoolEmUp.MSF) as data in PE.
        // Complete implementation requires analysis of the specific format of the setup.
        result.error_message =
            " Extraction of PE setup requires analysis of installer resources (not implemented)";
        return result;
    }

    result.error_message = "Unsupported setup format for static extraction";
    return result;
}

} // namespace poolup::import::setup
