#pragma once

#include "config.h"
#include "session.h"
#include <asio/awaitable.hpp>

namespace xirc::motd {
    asio::awaitable<void> send_motd(Session& session, const Config& config);
}
