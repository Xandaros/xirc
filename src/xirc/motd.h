#pragma once

#include "session.h"
#include <asio/awaitable.hpp>

namespace xirc::motd {
    void send_motd(MessageResponse& response, Session& session);
}
