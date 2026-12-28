#pragma once

#include <cstddef>
#include <string>

namespace xirc {
struct Config {
    size_t nicklen;
    size_t userlen;

    std::string hostname;
    std::string motd;
};
}
