#pragma once

#include "serverstate.h"
#include "session.h"
#include <asio/awaitable.hpp>
#include <string_view>

namespace xirc::registration {
    /// Handle an incoming message for a session that is still unregistered.
    asio::awaitable<void> handle_message(Session& session, std::string_view message);
}
