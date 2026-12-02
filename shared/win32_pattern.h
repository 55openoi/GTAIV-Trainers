#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
#include <cstring>

namespace gta4 {

struct PatternByte {
    uint8_t value;
    bool wildcard;
};

inline std::vector<PatternByte> ParsePattern(const char* sig) {
    std::vector<PatternByte> out;
    if (!sig) return out;
    const char* p = sig;
    while (*p) {
        while (*p == ' ' || *p == '\t') ++p;
        if (!*p) break;
        if (*p == '?') {
            out.push_back({0, true});
            while (*p == '?') ++p;
        } else {
            auto hexVal = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };
            int hi = hexVal(p[0]);
            int lo = p[1] ? hexVal(p[1]) : -1;
            if (hi >= 0 && lo >= 0) {
                out.push_back({static_cast<uint8_t>((hi << 4) | lo), false});
                p += 2;
            } else {
                ++p;
            }
        }
    }
    return out;
}

inline size_t FindPatternNthInBuffer(const uint8_t* buf, size_t size, const char* sig, size_t nth) {
    auto pat = ParsePattern(sig);
    if (pat.empty() || !buf || size < pat.size()) return static_cast<size_t>(-1);
    const size_t limit = size - pat.size();
    size_t seen = 0;
    for (size_t i = 0; i <= limit; ++i) {
        bool match = true;
        for (size_t j = 0; j < pat.size(); ++j) {
            if (!pat[j].wildcard && buf[i + j] != pat[j].value) {
                match = false;
                break;
            }
        }
        if (match) {
            if (seen == nth) return i;
            ++seen;
        }
    }
    return static_cast<size_t>(-1);
}

inline size_t FindPatternInBuffer(const uint8_t* buf, size_t size, const char* sig) {
    return FindPatternNthInBuffer(buf, size, sig, 0);
}

} // namespace gta4
