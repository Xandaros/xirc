#pragma once

#include "message.h"
#include "numeric.h"
#include "serverstate.h"
#include "session.h"
#include <asio/awaitable.hpp>
#include <memory>

namespace xirc::nick {
    inline asio::awaitable<bool> handle_message(std::shared_ptr<Session> session, MessageView mes) {
        if (mes.parameters.size() < 1) {
            // NICK has its own special error
            Message error = session->numeric(numeric::ERR_NONICKNAMEGIVEN, {"No nickname given"});
            co_await session->send(error.to_string());
            co_return false;
        }
        std::string_view new_nick = mes.parameters[0];

        if (!is_valid_nick(new_nick, session->server_state().config().nicklen)) {
            co_await session->send(session->numeric(numeric::ERR_ERRONEOUSNICKNAME, {new_nick, "Erroneous nickname"}).to_string());
            co_return false;
        }

        bool success = co_await session->server_state().change_nick(session->nickname(), std::string(new_nick), session);
        if (!success) {
            co_await session->send(session->numeric(numeric::ERR_NICKNAMEINUSE, {new_nick, "Nickname is already in use"}).to_string());
            co_return false;
        }

        session->set_nickname(std::string(mes.parameters[0]));
        co_return true;
    }
}
