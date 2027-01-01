#include "session.h"
#include "config.h"
#include "message.h"
#include "nick.h"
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

Session::Session(tcp::socket socket, tcp::endpoint endpoint, ServerState& server_state) :
    server_state_(server_state),
    socket_(std::move(socket)),
    send_queue_(socket_.get_executor(), 16),
    host_ready_event_(socket_.get_executor(), asio::steady_timer::duration::max()),
    remote_endpoint_(std::move(endpoint)),
    registered_(false) {}

void Session::start() {
    asio::co_spawn(this->socket_.get_executor(), [self = shared_from_this()] {return self->reader();}, asio::detached);
    asio::co_spawn(this->socket_.get_executor(), [self = shared_from_this()] {return self->writer();}, asio::detached);
    asio::co_spawn(this->socket_.get_executor(), [self = shared_from_this()] {return self->resolve_host();}, asio::detached);
}

asio::awaitable<void> Session::enqueue_send(Session::data_t data) {
    co_await this->send_queue_.async_send(asio::error_code{}, std::move(data), asio::use_awaitable);
}

asio::awaitable<void> Session::send(std::string data) {
    Session::data_t d = std::move(data);
    return this->enqueue_send(std::move(d));
}

asio::awaitable<void> Session::send(std::shared_ptr<const std::string> data) {
    Session::data_t d = std::move(data);
    return this->enqueue_send(std::move(d));
}

asio::awaitable<void> Session::close() {
    // Coroutine because it must run on the correct strand.
    // It would work fine as a normal function, but might give the impression that it is safe to call from anywhere
    this->socket_.close();
    this->send_queue_.close();
    co_return;
}

asio::awaitable<void> Session::resolve_host() {
    // Signal anyone waiting on host resolution when this goes out of scope
    struct SignalFinally {
        asio::steady_timer& event;
        ~SignalFinally() {
            std::println("Host resolution complete");
            this->event.cancel();
        }
    } signal(this->host_ready_event_);

    const Config& config = this->server_state().config();

    // TODO: Replace with a name resolution library that can handle timeouts better
    // As it stands, repeated stalled lookups will block looksups for future connections, causing lookup failures that would have succeeded
    std::shared_ptr<tcp::resolver> resolver = std::make_shared<tcp::resolver>(this->socket_.get_executor());

    co_await this->send(std::format(":{} NOTICE * :Looking up your hostname...", config.hostname));

    try {
        auto hosts = co_await resolver->async_resolve(this->remote_endpoint(), asio::use_awaitable);

        for (auto& host : hosts) {
            auto addresses = co_await resolver->async_resolve(host.host_name(), "", asio::use_awaitable);

            for (auto& address : addresses) {
                if (address.endpoint().address() == this->remote_endpoint().address()) {
                    if (this->hostname() != "") {
                        // Hostname already set from registration
                        co_return;
                    }
                    this->set_hostname(host.host_name());
                    co_await this->send(std::format(":{} NOTICE * :Found your hostname: {}", config.hostname, this->hostname_));

                    co_return;
                }
            }
        }
    } catch (const asio::system_error&) { // NOLINT(bugprone-empty-catch)
        // Fall through
    }

    if (this->hostname() != "") {
        // Hostname already set from registration
        co_return;
    }

    this->set_hostname(this->remote_endpoint().address().to_string());
    co_await this->send(std::format(":{} NOTICE * :Failed to find your hostname.", config.hostname));
}

Message Session::numeric(std::string_view code, std::initializer_list<std::string_view> params) {
    Message ret{
        .prefix = this->server_state_.config().hostname,
        .command = std::string(code),
    };
    ret.parameters.push_back(this->nickname_.empty() ? "*" : this->nickname_);
    for (auto param : params) {
        ret.parameters.push_back(std::string(param));
    }

    return ret;
}

static asio::awaitable<void> handle_message(MessageResponse& response, std::shared_ptr<Session> session, std::string_view message_string) {
    const Config& config = session->server_state().config();

    auto message = MessageView::parse(message_string);
    if (!message) {
        Message reply;
        switch (message.error()) {
            case MessageParseError::EmptyCommand:
                reply = session->numeric(numeric::ERR_UNKNOWNCOMMAND, {"*", "Unknown command"});
                break;
            case MessageParseError::TooManyArguments:
                reply = session->numeric(numeric::ERR_UNKNOWNERROR, {"*", "Too many parameters"});
                break;
        }
        response.send(std::move(reply));
        co_return;
    }

    switch (message->command) {
        case Command::UNKNOWN:
        case Command::NUMERIC:
            response.send(session->numeric(numeric::ERR_UNKNOWNCOMMAND, {message->command_string, "Unknown command"}));
            co_return;
        case Command::USER:
            response.send(session->numeric(numeric::ERR_ALREADYREGISTERED, {message->command_string, "You may not reregister"}));
            co_return;
        case Command::NICK:
            {
                std::string prefix = session->prefix();
                bool success = co_await nick::handle_message(response, session, *message);
                if (!success) co_return;

                // TODO: Broadcast nick change
                response.send(Message{.prefix = prefix, .command = "NICK", .parameters = {session->nickname()}});
                co_return;
            }
        case Command::QUIT:
            // TODO: Broadcast quit on session close
            response.send(Message{.prefix = config.hostname, .command = "ERROR", .parameters = {"Quit"}});
            response.close();
            co_return;
    }
}

asio::awaitable<void> Session::reader() {
    struct Guard {
        Session& session;
        ~Guard() {
            this->session.send_queue_.close();
            asio::co_spawn(this->session.socket_.get_executor(), [&state = this->session.server_state(), nickname = this->session.nickname()] -> asio::awaitable<void> {
                    co_await state.clean_session(nickname);
                }, asio::detached);
        }
    } guard(*this);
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
        } else if (error) {
            std::println("Error: {}", error.message());

            co_return;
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

        if (auto nul = line.find('\0')) {
            line = line.substr(0, nul);
        }

        std::println("Message: {}", line);
        std::println();

        MessageResponse response;
        if (this->is_registered()) {
            co_await handle_message(response, shared_from_this(), line);
        } else {
            co_await registration::handle_message(response, shared_from_this(), line);
            co_await registration::finish(response, *this);
        }

        for (const auto& [target, messages] : response.messages()) {
            if (target.empty()) {
                for (const auto& mes : messages) {
                    co_await this->send(mes.to_string());
                }
            } else {
                // TODO
            }
        }

        if (response.should_close()) {
            co_await this->close();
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
            const auto& inner = std::get<std::shared_ptr<const std::string>>(data);
            buffers[0] = asio::buffer(*inner);
        }
        auto bytes_written = co_await asio::async_write(this->socket_, buffers, asio::use_awaitable);
        if (bytes_written != buffers[0].size() + buffers[1].size()) {
            this->send_queue_.close();
        }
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

asio::steady_timer& Session::host_ready_event() {
    return this->host_ready_event_;
}

const asio::steady_timer& Session::host_ready_event() const {
    return this->host_ready_event_;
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

    this->prefix_ = std::move(prefix);
}
