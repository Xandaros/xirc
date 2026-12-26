#pragma once

#include "config.h"
#include "util.h"
#include <asio/any_io_executor.hpp>
#include <asio/awaitable.hpp>
#include <asio/strand.hpp>
#include <memory>
#include <optional>
#include <string_view>
#include <unordered_map>

namespace xirc {

class Session;

/// Represents the global state of the server.
class ServerState {
    public:
        ServerState(asio::any_io_executor executor, Config config);
        asio::awaitable<bool> change_nick(std::string_view old_nick, std::string new_nick, std::shared_ptr<Session> session);

        asio::awaitable<std::optional<std::shared_ptr<Session>>> get_session_by_nick(std::string_view nick);

        asio::awaitable<void> clean_session(const std::string_view nickname);

        const Config& config() const {
            return this->config_;
        }

        /// Return the server's hostname
        const std::string& get_hostname() const;

    private:
        std::unordered_map<std::string, std::weak_ptr<Session>, NickHash, NickCompare> nicks_;
        asio::strand<asio::any_io_executor> strand_;
        Config config_;

        std::string hostname = "localhost";
};

}
