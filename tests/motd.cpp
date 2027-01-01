#include "motd.h"
#include "config.h"
#include "message.h"
#include "numeric.h"
#include "serverstate.h"
#include "session.h"
#include <asio/io_context.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <cstddef>
#include <ranges>
#include <vector>

using namespace xirc;

static MessageResponse responses_from_config(Config config) {
    asio::io_context context;

    ServerState state(context.get_executor(), std::move(config));

    asio::ip::tcp::socket sock(context.get_executor());

    Session session(std::move(sock), {}, state);

    MessageResponse response;
    xirc::motd::send_motd(response, session);

    return response;
}

static std::vector<std::string_view> commands(const std::vector<Message>& messages) {
    return messages | std::views::transform([](const Message& mes) {return std::string_view(mes.command);})
                    | std::ranges::to<std::vector<std::string_view>>();
}

TEST_CASE("MOTD", "[motd]") {
    MessageResponse response = responses_from_config(Config {
        .motd = "Hello World"
        });

    REQUIRE(response.messages().contains(""));

    auto responses = response.messages().at("");

    REQUIRE(commands(responses) == std::vector{numeric::RPL_MOTDSTART, numeric::RPL_MOTD, numeric::RPL_ENDOFMOTD});

    REQUIRE(responses[1].parameters.size() == 2);
    CHECK(responses[1].parameters[1] == "Hello World");
}

TEST_CASE("MOTD: Line handling", "[motd]") {
    auto [motd, expected] = GENERATE(table<std::string, std::vector<std::string>>({
            {"One line\nNext line", {"One line", "Next line"}},
            {"One line\r\nNext line", {"One line", "Next line"}},
            {"One line\nNext line\n", {"One line", "Next line"}},
            {"One line\r\nNext line\r\n", {"One line", "Next line"}},
            {"One line\n\nAfter blank", {"One line", "", "After blank"}},
            {"One line\r\n\r\nAfter blank", {"One line", "", "After blank"}},
            {"One line\n\n\nAfter blank", {"One line", "", "", "After blank"}},
            {"One line\r\n\r\n\r\nAfter blank", {"One line", "", "", "After blank"}},
        }));

    MessageResponse response = responses_from_config(Config {
        .motd = motd,
        });

    REQUIRE(response.messages().contains(""));

    auto responses = response.messages().at("");

    REQUIRE(responses.size() == expected.size() + 2);

    CHECK(responses[0].command == numeric::RPL_MOTDSTART);
    CHECK(responses[responses.size() - 1].command == numeric::RPL_ENDOFMOTD);
    for (size_t i = 0; i < expected.size(); ++i) {
        CHECK(responses[i+1].command == numeric::RPL_MOTD);
        REQUIRE(responses[i+1].parameters.size() == 2);
        CHECK(responses[i+1].parameters[1] == expected[i]);
    }
}

TEST_CASE("MOTD: Empty", "[motd]") {
    MessageResponse response = responses_from_config(Config{});

    REQUIRE(response.messages().contains(""));

    auto responses = response.messages().at("");

    REQUIRE(commands(responses) == std::vector{numeric::ERR_NOMOTD});
}
