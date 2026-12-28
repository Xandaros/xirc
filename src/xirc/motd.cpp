#include "motd.h"
#include "message.h"
#include "numeric.h"
#include "util.h"
#include <asio/awaitable.hpp>
#include <format>
#include <ranges>
#include <string_view>

namespace xirc::motd {

    asio::awaitable<void> send_motd(Session &session, const Config &config) {
        // Maximum full length: 512
        // :
        // <hostname>
        // space
        // RPL_MOTD (3 digit numeric)
        // space
        // <nickname>
        // space
        // :
        // <motd>
        // CRLF
        const size_t overhead = 1 + config.hostname.length() + 1 + 3 + 1 + session.nickname().length() + 2 + 2;

        if (config.motd.empty() || overhead >= 512) {
            co_await session.send(session.numeric(numeric::ERR_NOMOTD, {"No MOTD"}).to_string());
            co_return;
        }

        co_await session.send(session.numeric(numeric::RPL_MOTDSTART,
                              {std::format("- {} Message of the day -", config.hostname)}).to_string());

        std::string_view motd(config.motd);
        if (motd.ends_with('\n')) {
            motd.remove_suffix(1);
        }
        
        const size_t max_len = 512 - overhead;

        for (const auto& line : motd | std::views::split('\n')) {
            if (line.empty()) {
                // Preserve empty lines
                co_await session.send(session.numeric(numeric::RPL_MOTD, {""}).to_string());
                continue;
            }

            std::string_view line_view(line);
            if (line_view.ends_with('\r')) {
                line_view.remove_suffix(1);
            }

            for (const auto& chunk : text_chunks(line_view, max_len)) {
                co_await session.send(session.numeric(numeric::RPL_MOTD, {chunk}).to_string());
            }
        }

        co_await session.send(session.numeric(numeric::RPL_ENDOFMOTD, {"End of /MOTD command"}).to_string());

        co_return;
    }
}
