#pragma once

#include <algorithm>
#include <string>

namespace xirc {
/// Turn a string into lowercase using the ascii casemapping as specified in the "Modern IRC" specification.
inline void to_irc_lower(std::string& s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c){ return std::tolower(c); });
}
}
