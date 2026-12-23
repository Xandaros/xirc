#include "xirc/message.h"
#include "xirc/session.h"
#include "xirc/serverstate.h"
#include <asio/any_io_executor.hpp>
#include <asio/awaitable.hpp>
#include <asio/detail/chrono.hpp>
#include <asio/steady_timer.hpp>
#include <asio/this_coro.hpp>
#include <cstdlib>
#include <asio.hpp>
#include <memory>
#include <meta>
#include <print>

using tcp = asio::ip::tcp;

class Server {
public:
    Server(asio::any_io_executor executor) : executor_(executor), state_(executor) {
        asio::co_spawn(this->executor_, this->async_main(), asio::detached);
    }

    asio::awaitable<void> async_main() {
        auto executor = co_await asio::this_coro::executor;

        tcp::acceptor acceptor(executor, {tcp::v4(), 6667});

        for (;;) {
            tcp::socket sock = co_await acceptor.async_accept(asio::make_strand(executor), asio::use_awaitable);

            std::shared_ptr<xirc::Session> session = std::make_shared<xirc::Session>(std::move(sock), this->state_);
            session->start();
        }
    }

private:
    asio::any_io_executor executor_;
    xirc::ServerState state_;
};

void test() {
    using namespace xirc;
    std::string s = "@a=2;;b=5;asdqw=12gh   :qwe    NICK as   df :qw  er ty";
    //s = "";
    auto parsed = MessageView::parse(s);
    if (!parsed) {
        std::println("Error: {}", parsed.error());
        return;
    }
    MessageView mes = parsed.value();

    std::println("Tags: {}", mes.tag_string);
    std::println("Prefix: {}", mes.prefix);
    std::print("Command: {} (", mes.command_string);

    switch (mes.command) {
        case Command::NUMERIC:
            std::println("NUMERIC)");
            break;
        case Command::UNKNOWN:
            std::println("UNKNOWN)");
            break;
        default:
            std::println("KNOWN)");
            break;
    }

    std::println("Parameters: {}", mes.parameters);

    std::println("Tags: {}", mes.tags_escaped());
}

void test2() {
    using namespace xirc;
    Message mes = {.tags = {{"asd","fgh"}, {"qwe", "rty"}}, .prefix = "Xandaros", .command = "NICK", .parameters = {{"Yotanido"}}};
    std::println("Message:");
    std::println("{}", mes);
}

int main() {
    test();
    test2();
    asio::io_context io_context;
    Server server(io_context.get_executor());

    io_context.run();
    return EXIT_SUCCESS;
}
