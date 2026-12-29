#pragma once

#include <algorithm>
#include <generator>
#include <string>

namespace xirc {
/// Turn a char into lowercase using the ascii casemapping as specified in the "Modern IRC" specification.
constexpr char irc_lower(char c) noexcept {
    if (c >= 'A' && c <= 'Z') {
        return c - 'A' + 'a';
    } else {
        return c;
    }
}

/// Turn a string into lowercase using the ascii casemapping as specified in the "Modern IRC" specification.
inline void to_irc_lower(std::string& s) {
    std::transform(s.begin(), s.end(), s.begin(), irc_lower);
}

inline bool is_valid_nick(std::string_view nick, size_t max_len) noexcept {
    if (nick.empty() || nick.size() > max_len) {
        return false;
    }

    // TODO: Check based on configured prefixes (chantype, membership prefix, etc)
    constexpr char ILLEGAL_PREFIX[] = {'$', ':', '#', '&'};
    for (char c : ILLEGAL_PREFIX) {
        if (nick.starts_with(c)) {
            return false;
        }
    }

    constexpr char ILLEGAL_CHARS[] = {' ', ',', '*', '?', '!', '@', '\0', '\r', '\n'};
    for (char c : ILLEGAL_CHARS) {
        if (nick.contains(c)) {
            return false;
        }
    }
    return true;
}

inline bool is_valid_username(std::string_view user, size_t max_len) noexcept {
    if (user.empty() || user.size() > max_len) {
        return false;
    }

    return std::all_of(user.begin(), user.end(), [] (char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        });
}

/// Case-insensitive hasher
struct NickHash {
    using is_transparent = void;
    size_t operator()(std::string_view sv) const noexcept {
        // Using FNV-1a

        size_t hash = 0xcbf29ce484222325ull;
        for (unsigned char c : sv) {
            hash ^= static_cast<unsigned char>(irc_lower(c));
            hash *= 0x100000001b3ull;
        }
        return hash;
    }
};

/// Case-insensitive comparator
struct NickCompare {
    using is_transparent = void;
    bool operator()(std::string_view a, std::string_view b) const noexcept {
        return std::ranges::equal(a, b, {}, irc_lower, irc_lower);
    }
};

/// Separate a string_view into chunks of at most `chunk_size` bytes
/// When possible, the split will happen at a space, and the space will not remain in the output
/// Otherwise, the split will happen at a UTF-8 codepoint, meaning the output chunks will always be valid UTF-8
/// If given empty input, a single empty chunk is returned
std::generator<std::string_view> text_chunks(std::string_view sv, size_t chunk_size);
}
