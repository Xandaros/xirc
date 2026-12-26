#pragma once

#include "serverstate.h"
#include "session.h"
#include <asio/awaitable.hpp>
#include <memory>
#include <string_view>

namespace xirc::registration {
    /// Handle an incoming message for a session that is still unregistered.
    asio::awaitable<void> handle_message(std::shared_ptr<Session> session, std::string_view message);
}
