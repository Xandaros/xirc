#include "config.h"
#include "xirc/session.h"
#include "xirc/serverstate.h"
#include "CLI11.hpp"
#include <asio/any_io_executor.hpp>
#include <asio/awaitable.hpp>
#include <asio/detail/chrono.hpp>
#include <asio/steady_timer.hpp>
#include <asio/this_coro.hpp>
#include <cstdlib>
#include <asio.hpp>
#include <memory>
#include <meta>

using tcp = asio::ip::tcp;

class Server {
public:
    Server(asio::any_io_executor executor, xirc::Config config) : executor_(executor), state_(executor, config) {
        asio::co_spawn(this->executor_, this->async_main(), asio::detached);
    }

    asio::awaitable<void> async_main() {
        auto executor = co_await asio::this_coro::executor;

        tcp::acceptor acceptor(executor, {tcp::v4(), 6667});

        for (;;) {
            auto [ec, sock] = co_await acceptor.async_accept(asio::make_strand(executor), asio::as_tuple(asio::use_awaitable));
            if (ec) {
                using namespace std::chrono_literals;
                // Error while trying to accept
                // Wait a short moment in case the error is persistent - prevents busy waiting

                asio::steady_timer timer(executor);
                timer.expires_after(100ms);
                co_await timer.async_wait(asio::as_tuple(asio::use_awaitable));
                continue;
            }

            tcp::endpoint endpoint = sock.remote_endpoint(ec);
            if (ec) {
                // Client disconnected or otherwise invalid
                continue;
            }

            std::shared_ptr<xirc::Session> session = std::make_shared<xirc::Session>(std::move(sock), std::move(endpoint), this->state_);
            session->start();
        }
    }

private:
    asio::any_io_executor executor_;
    xirc::ServerState state_;
};

int main(int argc, char **argv) {
    xirc::Config config;
    CLI::App app{"XIRC Server"};
    argv = app.ensure_utf8(argv);

    app.add_option("--nicklen", config.nicklen, "Maximum length of a nickname")->default_val(15);
    app.add_option("--userlen", config.userlen, "Maximum length of a username")->default_val(15);

    CLI11_PARSE(app, argc, argv);

    std::println("Nicklen: {}", config.nicklen);
    std::println("Userlen: {}", config.userlen);

    asio::io_context io_context;
    Server server(io_context.get_executor(), config);

    io_context.run();
    return EXIT_SUCCESS;
}
