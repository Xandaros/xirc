#include "serverstate.h"
#include "session.h"
#include "util.h"
#include <asio.hpp>
#include <asio/awaitable.hpp>

using namespace xirc;

ServerState::ServerState(asio::any_io_executor executor) : nicks_(), strand_(executor) {

}

asio::awaitable<bool> ServerState::register_nick(std::string nickname, std::shared_ptr<Session> session) {
    co_return co_await asio::co_spawn(this->strand_, [this, nickname = std::move(nickname), session = std::move(session)] mutable -> asio::awaitable<bool> {
            to_irc_lower(nickname);

            if (this->nicks_.contains(nickname)) {
                co_return false;
            }

            this->nicks_[nickname] = session;
            co_return true;
        }, asio::use_awaitable);
}

const std::string& ServerState::get_hostname() const {
    return this->hostname;
}
