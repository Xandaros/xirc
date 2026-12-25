#pragma once

#include <asio/any_io_executor.hpp>
#include <asio/awaitable.hpp>
#include <asio/strand.hpp>
#include <memory>
#include <unordered_map>

namespace xirc {

class Session;

/// Represents the global state of the server.
class ServerState {
    public:
        ServerState(asio::any_io_executor executor);
        asio::awaitable<bool> register_nick(std::string nickname, std::shared_ptr<Session> session);

        /// Return the server's hostname
        const std::string& get_hostname() const;

    private:
        std::unordered_map<std::string, std::shared_ptr<Session>> nicks_;
        asio::strand<asio::any_io_executor> strand_;

        std::string hostname = "localhost";
};

}
