#include "registration.h"
#include "message.h"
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
    co_await session->send(error.to_string());\
    co_return;\
}

asio::awaitable<void> registration::handle_message(std::shared_ptr<Session> session, std::string_view message) {
    auto mes = MessageView::parse(message);
    if (!mes) {
        co_return;
    }

    const Config& config = session->server_state().config();

    switch (mes->command) {
        case Command::NICK: {
            if (mes->parameters.size() < 1) {
                // NICK has its own special error
                Message error = session->numeric(numeric::ERR_NONICKNAMEGIVEN, {"No nickname given"});
                co_await session->send(error.to_string());
                co_return;
            }
            std::string_view new_nick = mes->parameters[0];

            if (!is_valid_nick(new_nick, config.nicklen)) {
                co_await session->send(session->numeric(numeric::ERR_ERRONEOUSNICKNAME, {new_nick, "Erroneous nickname"}).to_string());
                co_return;
            }

            bool success = co_await session->server_state().change_nick(session->nickname(), std::string(new_nick), session);
            if (!success) {
                co_await session->send(session->numeric(numeric::ERR_NICKNAMEINUSE, {new_nick, "Nickname is already in use"}).to_string());
                co_return;
            }

            session->set_nickname(std::string(mes->parameters[0]));
            break;
        }
        case Command::USER:
            {
                ENSURE_PARAMS(*mes, "USER", 4);

                if (!is_valid_username(mes->parameters[0], config.userlen)) {
                    Message reply {
                        .prefix = session->server_state().get_hostname(),
                        .command = "NOTICE",
                        .parameters = {session->nickname().empty() ? "*" : session->nickname(),
                                       "Your username is invalid. Only alphanumeric ascii usernames are allowed."},
                    };
                    co_await session->send(reply.to_string());
                    co_await session->close();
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

    if (!session->nickname().empty() && !session->username().empty()) {
        if (session->hostname().empty()) {
            // Hostname resolution has not finished yet
            using namespace std::chrono_literals;

            co_await session->host_ready_event().async_wait(asio::cancel_after(3s, asio::as_tuple(asio::use_awaitable)));
        }
        if (session->hostname().empty()) {
            // Hostname resolution failed, fall back to IP address
            session->set_hostname(session->remote_endpoint().address().to_string());
            co_await session->send(std::format(":{} NOTICE * :Failed to find your hostname.", session->server_state().get_hostname()));
        }
        // TODO: Actual registration in ServerState
        session->set_registered(true);

        co_await session->send(session->numeric(numeric::RPL_WELCOME, {"Welcome to xirc"}).to_string());
        co_await session->send(session->numeric(numeric::RPL_YOURHOST,
                              {std::format("Your host is {}, running version 0.0.1",
                                           session->server_state().get_hostname())}).to_string());
        co_await session->send(session->numeric(numeric::RPL_CREATED, {"This server was created sometime."}).to_string());
        co_await session->send(session->numeric(numeric::RPL_MYINFO, {"xirc 0.0.1 _ _"}).to_string());
        //co_await session->send(session->numeric(numeric::RPL_ISUPPORT, {"CASEMAPPING=ascii", "are supported by this server"}).to_string());
        co_await version::send_isupport(*session, session->server_state().config());
        co_await session->send(session->numeric(numeric::ERR_NOMOTD, {"No MOTD"}).to_string());
    }
}
