#ifndef POOLUP_INI_H
#define POOLUP_INI_H

// ============================================================================
// Text form of one poolemup.ini section, for a key/value host.
//
// The original reads and writes poolemup.ini through the Win32 profile API
// (GetPrivateProfileStringA / GetPrivateProfileIntA / WritePrivateProfileStringA,
// wrapped by 0x42dd20, 0x42ddb0, 0x42de90 and 0x42df00). Section names and keys
// are case-insensitive there; this text form keeps the bytes as written.
// ============================================================================

#include <map>
#include <string>
#include <string_view>

namespace poolup::ini {

// Key/value contents of one section.
using Section = std::map<std::string, std::string, std::less<>>;

// One "Key=Value" line per entry.
[[nodiscard]] std::string format(const Section& values);

// Splits on LF, drops CR, ignores empty lines and lines without '='.
// The first '=' separates key and value.
[[nodiscard]] Section parse(std::string_view text);

// GetPrivateProfileIntA: atoi of the value, `fallback` when the key is
// missing.
[[nodiscard]] int value(const Section& values, std::string_view key,
                        int fallback = 0);

} // namespace poolup::ini

#endif // POOLUP_INI_H
