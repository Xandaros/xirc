#pragma once

#include "message.h"
#include "numeric.h"
#include "serverstate.h"
#include "session.h"
#include <asio/awaitable.hpp>
#include <memory>

namespace xirc::nick {
    inline asio::awaitable<bool> handle_message(MessageResponse& response, std::shared_ptr<Session> session, MessageView mes) {
        if (mes.parameters.size() < 1) {
            // NICK has its own special error
            Message error = session->numeric(numeric::ERR_NONICKNAMEGIVEN, {"No nickname given"});
            response.send(std::move(error));
            co_return false;
        }
        std::string_view new_nick = mes.parameters[0];

        if (!is_valid_nick(new_nick, session->server_state().config().nicklen)) {
            response.send(session->numeric(numeric::ERR_ERRONEOUSNICKNAME, {new_nick, "Erroneous nickname"}));
            co_return false;
        }

        bool success = co_await session->server_state().change_nick(session->nickname(), std::string(new_nick), session);
        if (!success) {
            response.send(session->numeric(numeric::ERR_NICKNAMEINUSE, {new_nick, "Nickname is already in use"}));
            co_return false;
        }

        session->set_nickname(std::string(mes.parameters[0]));
        co_return true;
    }
}
