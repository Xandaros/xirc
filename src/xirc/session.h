#pragma once
#include "message.h"
#include <asio.hpp>
#include <asio/awaitable.hpp>
#include <asio/concurrent_channel.hpp>
#include <asio/error_code.hpp>
#include <asio/ip/basic_endpoint.hpp>
#include <asio/steady_timer.hpp>
#include <initializer_list>
#include <memory>
#include <print>
#include <string_view>
#include <variant>

namespace xirc {

class ServerState;

class Session : public std::enable_shared_from_this<Session> {
public:
    Session(asio::ip::tcp::socket, asio::ip::tcp::endpoint endpoint, ServerState& server_state);
    void start();
    asio::awaitable<void> send(std::string);
    asio::awaitable<void> send(std::shared_ptr<const std::string>);
    asio::awaitable<void> close();

    bool is_registered() const;
    void set_registered(bool registered);

    const std::string& nickname() const;
    void set_nickname(std::string);

    const std::string& hostname() const;
    void set_hostname(std::string);

    const std::string& username() const;
    void set_username(std::string);

    const std::string& prefix() const;

    ServerState& server_state() const {
        return this->server_state_;
    }

    const asio::ip::tcp::endpoint& remote_endpoint() const {
        return this->remote_endpoint_;
    }

    asio::steady_timer& host_ready_event();
    const asio::steady_timer& host_ready_event() const;

    Message numeric(std::string_view code, std::initializer_list<std::string_view> params);

    ~Session() {
        std::println("Session closed: {}", this->prefix());
    }

private:
    using data_t = std::variant<std::string, std::shared_ptr<const std::string>>;

    asio::awaitable<void> reader();
    asio::awaitable<void> writer();
    asio::awaitable<void> resolve_host();
    asio::awaitable<void> enqueue_send(data_t);
    void update_prefix();

    ServerState& server_state_;
    asio::ip::tcp::socket socket_;
    asio::concurrent_channel<void(asio::error_code, data_t)> send_queue_;
    asio::steady_timer host_ready_event_;
    asio::ip::tcp::endpoint remote_endpoint_;

    std::string hostname_;
    std::string username_;
    std::string nickname_;
    std::string prefix_;

    bool registered_;
};

}
