#pragma once

#include "message.h"
#include "serverstate.h"
#include "session.h"
#include <asio/awaitable.hpp>
#include <memory>
#include <string_view>

namespace xirc::registration {
    /// Handle an incoming message for a session that is still unregistered.
    asio::awaitable<void> handle_message(MessageResponse& response, std::shared_ptr<Session> session, std::string_view message);

    /// Attempt to finish registration.
    ///
    /// Will only finish registration if registration is actually complete.
    /// Does nothing otherwise.
    asio::awaitable<void> finish(MessageResponse& response, Session& session);
}
