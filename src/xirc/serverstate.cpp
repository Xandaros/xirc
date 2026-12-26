#include "serverstate.h"
#include "config.h"
#include "session.h"
#include "util.h"
#include <asio.hpp>
#include <asio/awaitable.hpp>
#include <memory>
#include <optional>
#include <string_view>

using namespace xirc;

ServerState::ServerState(asio::any_io_executor executor, Config config) : nicks_(), strand_(executor), config_(config) {

}

asio::awaitable<bool> ServerState::change_nick(std::string_view old_nick, std::string new_nick, std::shared_ptr<Session> session) {
    co_return co_await asio::co_spawn(this->strand_, [this, old_nick, new_nick = std::move(new_nick), session = std::move(session)] mutable -> asio::awaitable<bool> {
            auto it = this->nicks_.find(new_nick);

            // If the new nick exists and isn't an expired weak_ptr, the nick is already in use
            if (it != this->nicks_.end() && !NickCompare{}(old_nick, new_nick) && !it->second.expired()) {
                co_return false;
            }

            this->nicks_.erase(old_nick);
            this->nicks_.erase(new_nick);

            this->nicks_.emplace(std::move(new_nick), session);
            co_return true;
        }, asio::use_awaitable);
}

asio::awaitable<std::optional<std::shared_ptr<Session>>> ServerState::get_session_by_nick(std::string_view nick) {
    co_return co_await asio::co_spawn(this->strand_, [this, nick] -> asio::awaitable<std::optional<std::shared_ptr<Session>>> {
            auto it = this->nicks_.find(nick);
            if (it == this->nicks_.end()) {
                co_return std::nullopt;
            }

            auto session = it->second.lock();
            if (session) {
                co_return session;
            }

            co_return std::nullopt;
        }, asio::use_awaitable);
}

asio::awaitable<void> ServerState::clean_session(const std::string_view nickname) {
    co_return co_await asio::co_spawn(this->strand_, [this, nickname] -> asio::awaitable<void> {
            this->nicks_.erase(nickname);
            co_return;
        }, asio::use_awaitable);
}

const std::string& ServerState::get_hostname() const {
    return this->hostname;
}
