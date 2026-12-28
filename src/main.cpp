#include "xirc/config.h"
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

using tcp = asio::ip::tcp;

class Server {
public:
    Server(asio::any_io_executor executor, xirc::Config config) : executor_(executor), state_(executor, std::move(config)) {
        asio::co_spawn(this->executor_, this->async_main(), asio::detached);
    }

    asio::awaitable<void> async_main() {
        auto executor = co_await asio::this_coro::executor;

        // TODO: make configurable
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

    app.set_config("--config", "config.toml", "Load configuration from a TOML file");

    app.add_option("--nicklen", config.nicklen, "Maximum length of a nickname")
        ->default_val(15)
        ->check(CLI::PositiveNumber);
    app.add_option("--userlen", config.userlen, "Maximum length of a username")
        ->default_val(15)
        ->check(CLI::PositiveNumber);

    app.add_option("--hostname", config.hostname, "Hostname of the server - should include a dot")
        ->required(true)
        ->check([] (const std::string& input) -> std::string {
                if (input.contains('\r') || input.contains('\n') || input.contains(' ') || input.contains('\0')) {
                    return "must not contain a newline, space, or null-byte";
                }
                if (input.contains('@') || input.contains('!')) {
                    // Technically, this doesn't really break anything
                    // but clients are wont to interpret this as forwarded from another user rather than straight from the server
                    return "must not contain @ or !";
                }
                return "";
            });

    app.add_option("--motd", config.motd, "Message of the day");

    app.add_flag("--print-config", [&app] (int64_t) {
            std::print("{}", app.config_to_str(CLI::ConfigOutputMode::Active));
            throw CLI::Success();
        }, "Print active config and exit")
        ->configurable(false)
        ->callback_priority(CLI::CallbackPriority::PreRequirementsCheck);

    app.add_flag("--create-config", [&app] (int64_t) {
            auto config_base = app.get_config_formatter_base();
            config_base->commentDefaults(true);
            std::print("{}", app.config_to_str(CLI::ConfigOutputMode::AllDefaults, true));
            throw CLI::Success();
        }, "Print the currently active config file, including defaults and descriptions")
        ->configurable(false)
        ->callback_priority(CLI::CallbackPriority::PreRequirementsCheck);

    CLI11_PARSE(app, argc, argv);

    // if (*print_config) {
    //     return EXIT_SUCCESS;
    // }

    asio::io_context io_context;
    Server server(io_context.get_executor(), std::move(config));

    io_context.run();
    return EXIT_SUCCESS;
}
