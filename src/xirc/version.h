#pragma once

#include "config.h"
#include "session.h"
#include <asio/awaitable.hpp>

namespace xirc::version {
    void send_isupport(MessageResponse& response, Session& session);
}
