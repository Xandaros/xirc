#include "session.h"
#include "message.h"
#include "numeric.h"
#include "registration.h"
#include "serverstate.h"
#include <array>
#include <asio.hpp>
#include <asio/as_tuple.hpp>
#include <asio/awaitable.hpp>
#include <asio/basic_streambuf.hpp>
#include <asio/buffer.hpp>
#include <asio/error.hpp>
#include <asio/streambuf.hpp>
#include <memory>
#include <print>
#include <string>

using namespace xirc;

using tcp = asio::ip::tcp;

Session::Session(tcp::socket socket, const ServerState& server_state) :
    server_state_(server_state),
    socket_(std::move(socket)),
    send_queue_(socket_.get_executor(), 16),
    registered_(false) {}

void Session::start() {
    asio::co_spawn(this->socket_.get_executor(), [self = shared_from_this()] {return self->reader();}, asio::detached);
    asio::co_spawn(this->socket_.get_executor(), [self = shared_from_this()] {return self->writer();}, asio::detached);
    asio::co_spawn(this->socket_.get_executor(), [self = shared_from_this()] {return self->resolve_host();}, asio::detached);
}

asio::awaitable<void> Session::enqueue_send(Session::data_t data) {
    co_await this->send_queue_.async_send(asio::error_code{}, data, asio::use_awaitable);
}

asio::awaitable<void> Session::send(std::string data) {
    Session::data_t d = data;
    return this->enqueue_send(d);
}

asio::awaitable<void> Session::send(std::shared_ptr<const std::string> data) {
    Session::data_t d = data;
    return this->enqueue_send(d);
}

asio::awaitable<void> Session::resolve_host() {
    tcp::resolver resolver(this->socket_.get_executor());

    co_await this->send(std::format(":{} NOTICE * :Looking up your hostname...", this->server_state_.get_hostname()));

    try {
        // TODO: Timeout. Canceling the resolver won't cancel the background thread running the resolving
        // A timeout is going to require a different approach to resolving hostnames
        auto hosts = co_await resolver.async_resolve(this->socket_.remote_endpoint(), asio::use_awaitable);

        for (auto& host : hosts) {
            auto addresses = co_await resolver.async_resolve(host.host_name(), "", asio::use_awaitable);

            for (auto& address : addresses) {
                if (address.endpoint().address() == this->socket_.remote_endpoint().address()) {
                    this->set_hostname(host.host_name());
                    co_await this->send(std::format(":{} NOTICE * :Found your hostname: {}", this->server_state_.get_hostname(), this->hostname_));
                    co_return;
                }
            }
        }
    } catch (const asio::system_error&) {
        // Fall through
    }

    this->hostname_ = this->socket_.remote_endpoint().address().to_string();
    co_await this->send(std::format(":{} NOTICE * :Failed to find your hostname.", this->server_state_.get_hostname()));
}

Message Session::numeric(std::string_view code, std::initializer_list<std::string_view> params) {
    Message ret{
        .prefix = this->server_state_.get_hostname(),
        .command = std::string(code),
    };
    ret.parameters.push_back(this->nickname_.empty() ? "*" : this->nickname_);
    for (auto param : params) {
        ret.parameters.push_back(std::string(param));
    }

    return ret;
}

asio::awaitable<void> Session::reader() {
    constexpr int BUF_SIZE = 512 + 4096; // Message + client tags
    auto executor = co_await asio::this_coro::executor;

    std::string buffer;
    buffer.reserve(BUF_SIZE);

    // True while discarding data from an oversized line
    bool discarding = false;

    for (;;) {
        auto [error, line_length] = co_await asio::async_read_until(this->socket_, asio::dynamic_buffer(buffer, BUF_SIZE), '\n', asio::as_tuple(asio::use_awaitable));

        if (error == asio::error::not_found) {
            // Line too long
            if (!discarding) {
                // Only send once
                co_await this->send(this->numeric(numeric::ERR_INPUTTOOLONG, {"Input line too long"}).to_string());
            }
            discarding = true;
            buffer.clear();
            continue;
        } else if (error == asio::error::eof) {
            // Connection closed
            this->send_queue_.close();
            co_return;
        } else if (error) {
            // TODO: Unknown error
            std::println("Error: {}", error.message());
            continue;
        }

        if (discarding) {
            // Found end of oversized line
            buffer.erase(0, line_length);
            discarding = false;
            continue;
        }

        std::string_view line(buffer.data(), line_length - 1);
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }

        std::println("Message: {}", line);
        std::println();

        if (this->is_registered()) {
            // TODO
        } else {
            co_await registration::handle_message(*this, line);
        }

        buffer.erase(0, line_length);
    }
}

asio::awaitable<void> Session::writer() {
    auto executor = co_await asio::this_coro::executor;
    constexpr std::string_view crlf = "\r\n";

    std::array<asio::const_buffer, 2> buffers;
    buffers[1] = asio::buffer(crlf);

    for (;;) {
        auto data = co_await this->send_queue_.async_receive(asio::use_awaitable);

        if (const std::string *str = std::get_if<std::string>(&data)) {
            buffers[0] = asio::buffer(*str);
        } else {
            auto inner = std::get<std::shared_ptr<const std::string>>(data);
            buffers[0] = asio::buffer(*inner);
        }
        co_await asio::async_write(this->socket_, buffers, asio::use_awaitable);
    }
}

const std::string& Session::nickname() const {
    return this->nickname_;
}

void Session::set_nickname(std::string nick) {
    this->nickname_ = std::move(nick);
    this->update_prefix();
}

const std::string& Session::hostname() const {
    return this->hostname_;
}

void Session::set_hostname(std::string nick) {
    this->hostname_ = std::move(nick);
    this->update_prefix();
}

const std::string& Session::username() const {
    return this->username_;
}

void Session::set_username(std::string nick) {
    this->username_ = std::move(nick);
    this->update_prefix();
}

const std::string& Session::prefix() const {
    return this->prefix_;
}

bool Session::is_registered() const {
    return this->registered_;
}

void Session::set_registered(bool registered) {
    this->registered_ = registered;
}

void Session::update_prefix() {
    std::string prefix;
    prefix.reserve(this->nickname().length() + 1 + this->username().length() + 1 + this->hostname().length());

    prefix.append(this->nickname());

    if (!this->hostname().empty()) {
        // Username is only included if hostname is available
        if (!this->username().empty()) {
            prefix.push_back('!');
            prefix.append(this->username());
        }

        prefix.push_back('@');
        prefix.append(this->hostname());
    }

    this->prefix_ = prefix;
}
