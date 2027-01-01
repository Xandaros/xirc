#include "registration.h"
#include "message.h"
#include "motd.h"
#include "nick.h"
#include "numeric.h"
#include "serverstate.h"
#include "session.h"
#include "util.h"
#include "version.h"
#include <asio/awaitable.hpp>
#include <memory>

using namespace xirc;

#define ENSURE_PARAMS(mes, command, n) if ((mes).parameters.size() < (n)) {\
    Message error = session->numeric(numeric::ERR_NEEDMOREPARAMS, {command, "Not enough parameters"});\
    response.send(std::move(error));\
    co_return;\
}

asio::awaitable<void> registration::handle_message(MessageResponse& response, std::shared_ptr<Session> session, std::string_view message) {
    auto mes = MessageView::parse(message);
    if (!mes) {
        co_return;
    }

    const Config& config = session->server_state().config();

    switch (mes->command) {
        case Command::NICK: {
            co_await nick::handle_message(response, session, *mes);
            break;
        }
        case Command::USER:
            {
                ENSURE_PARAMS(*mes, "USER", 4);

                if (!is_valid_username(mes->parameters[0], config.userlen)) {
                    Message reply {
                        .prefix = config.hostname,
                        .command = "NOTICE",
                        .parameters = {session->nickname().empty() ? "*" : session->nickname(),
                                       "Your username is invalid. Only alphanumeric ascii usernames are allowed."},
                    };
                    response.send(std::move(reply));
                    response.close();
                    co_return;
                }

                std::string username;
                username.reserve(mes->parameters[0].size() + 1);

                if (!mes->parameters[0].starts_with('~')) {
                    username.push_back('~');
                }
                username.append(mes->parameters[0]);

                session->set_username(std::move(username));
                break;
            }
        default:
            break;
    }
}

asio::awaitable<void> registration::finish(MessageResponse &response, Session& session) {
    if (session.nickname().empty() || session.username().empty()) {
        // Registration not compelte
        co_return;
    }

    const Config& config = session.server_state().config();

    if (session.hostname().empty()) {
        // Hostname resolution has not finished yet
        using namespace std::chrono_literals;

        // Wait for host resolution, up to a maximum of three seconds
        co_await session.host_ready_event().async_wait(asio::cancel_after(3s, asio::as_tuple(asio::use_awaitable)));
    }
    if (session.hostname().empty()) {
        // Hostname resolution failed, fall back to IP address
        session.set_hostname(session.remote_endpoint().address().to_string());
        response.send(Message {
                .prefix = config.hostname,
                .command = "NOTICE",
                .parameters = {"Failed to find your hostname."}});
    }
    session.set_registered(true);

    response.send(session.numeric(numeric::RPL_WELCOME, {"Welcome to xirc"}));
    response.send(session.numeric(numeric::RPL_YOURHOST,
                          {std::format("Your host is {}, running version 0.0.1", config.hostname)}));
    response.send(session.numeric(numeric::RPL_CREATED, {"This server was created sometime."}));
    response.send(session.numeric(numeric::RPL_MYINFO, {"xirc 0.0.1 _ _"}));
    version::send_isupport(response, session);
    motd::send_motd(response, session);
}
