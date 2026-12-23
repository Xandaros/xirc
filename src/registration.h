#pragma once

#include "serverstate.h"
#include "session.h"
#include <asio/awaitable.hpp>
#include <string_view>

namespace xirc::registration {
    asio::awaitable<void> handle_message(Session& session, std::string_view message);
}
