#pragma once

#include "config.h"
#include "session.h"
#include <asio/awaitable.hpp>

namespace xirc::version {
    asio::awaitable<void> send_isupport(Session& session, Config config);
}
