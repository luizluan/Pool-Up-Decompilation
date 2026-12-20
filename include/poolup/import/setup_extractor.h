#ifndef POOLUP_IMPORT_SETUP_EXTRACTOR_H
#define POOLUP_IMPORT_SETUP_EXTRACTOR_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace poolup::import::setup {

// Result of setting format detection.
struct SetupFormat {
    bool is_setup = false;
    std::string format_name;          // ex.: "InstallShield", "Inno Setup", "custom", "unknown"
    uint32_t confidence = 0;          // 0..100
    std::vector<std::byte> signature; // bytes identifying the format
};

// Result of static extraction of the setup.
struct SetupExtraction {
    bool success = false;
    std::string error_message;
    std::vector<std::byte> exe_payload;   //  Pool 'm Up.exe extracted
    std::vector<std::byte> msf_payload;   // Media/PoolEmUp.MSF extracted
    std::string exe_path_inside;          //  relative path within setup
    std::string msf_path_inside;          //  relative path within setup
};

// Detects the format of an installer by subscription without executing it.
// Returns is_setup=false if not recognized as installer.
[[nodiscard]] SetupFormat detect_setup_format(std::span<const std::byte> data);

// Statistically extract Pool'm Up.exe and Media/PoolEmUp.MSF from a setup.
// Never run the installer or modify the system.
[[nodiscard]] SetupExtraction extract_setup_payload(std::span<const std::byte> data,
                                                    const SetupFormat& format);

} // namespace poolup::import::setup

#endif // POOLUP_IMPORT_SETUP_EXTRACTOR_H
