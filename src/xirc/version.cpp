#include "version.h"
#include "numeric.h"
#include "serverstate.h"
#include <asio/awaitable.hpp>
#include <ranges>

namespace xirc::version {

void send_isupport(MessageResponse& response, Session &session) {
    const Config& config = session.server_state().config();

    const std::array params = {
        std::string("CASEMAPPING=ascii"),
        std::format("NICKLEN={}", config.nicklen),
    };

    for (auto chunk : params | std::views::chunk(13)) {
        Message message = session.numeric(numeric::RPL_ISUPPORT, {});

        for (const auto& param : chunk) {
            message.parameters.push_back(param);
        }

        message.parameters.push_back("are supported by this server");
        response.send(std::move(message));
    }
}

}
