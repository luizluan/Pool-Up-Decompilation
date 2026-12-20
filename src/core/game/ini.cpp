// poolemup.ini section text (see include/poolup/ini.h).

#include <poolup/ini.h>

#include <cstddef>

namespace poolup::ini {

std::string format(const Section& values) {
    std::string text;
    for (const auto& [key, value] : values) {
        text += key;
        text += '=';
        text += value;
        text += '\n';
    }
    return text;
}

Section parse(std::string_view text) {
    Section values;
    while (!text.empty()) {
        const auto end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text = end == std::string_view::npos ? std::string_view{}
                                            : text.substr(end + 1);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (line.empty()) continue;
        const auto equals = line.find('=');
        if (equals == std::string_view::npos) continue;
        values[std::string(line.substr(0, equals))] =
            std::string(line.substr(equals + 1));
    }
    return values;
}

int value(const Section& values, std::string_view key, int fallback) {
    const auto it = values.find(key);
    if (it == values.end()) {
        return fallback;
    }
    // atoi, as GetPrivateProfileIntA uses it: whitespace, optional sign,
    // decimal digits, then stop.
    const std::string_view text = it->second;
    std::size_t i = 0;
    while (i < text.size() &&
           (text[i] == ' ' || text[i] == '\t' || text[i] == '\n' ||
            text[i] == '\r' || text[i] == '\f' || text[i] == '\v')) {
        ++i;
    }
    bool negative = false;
    if (i < text.size() && (text[i] == '-' || text[i] == '+')) {
        negative = text[i] == '-';
        ++i;
    }
    long parsed = 0;
    while (i < text.size() && text[i] >= '0' && text[i] <= '9') {
        parsed = parsed * 10 + (text[i] - '0');
        ++i;
    }
    return static_cast<int>(negative ? -parsed : parsed);
}

} // namespace poolup::ini
