#include "version.h"
#include "numeric.h"
#include "serverstate.h"
#include <asio/awaitable.hpp>
#include <ranges>

namespace xirc::version {

asio::awaitable<void> send_isupport(Session &session, Config config) {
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
        co_await session.send(message.to_string());
    }
}

}
