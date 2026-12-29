#include "util.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>

using namespace xirc;

TEST_CASE("irc_lower", "[util]") {
    CHECK(irc_lower('a') == 'a');
    CHECK(irc_lower('A') == 'a');
    CHECK(irc_lower('f') == 'f');
    CHECK(irc_lower('F') == 'f');
    CHECK(irc_lower('z') == 'z');
    CHECK(irc_lower('Z') == 'z');
    CHECK(irc_lower('5') == '5');
    CHECK(irc_lower('*') == '*');
}

TEST_CASE("to_irc_lower", "[util]") {
    std::string input = "aAfF5*zZg";
    to_irc_lower(input);
    CHECK(input == "aaff5*zzg");
}

TEST_CASE("to_irc_lower: empty", "[util]") {
    std::string input = "";
    to_irc_lower(input);
    CHECK(input == "");
}

TEST_CASE("is_valid_nick: simple", "[util]") {
    CHECK(is_valid_nick("SomeNick", 15));
}

TEST_CASE("is_valid_nick: empty", "[util]") {
    CHECK_FALSE(is_valid_nick("", 15));
}

TEST_CASE("is_valid_nick: illegal char", "[util]") {
    std::string input = GENERATE("With space", "With,comma", "With*asterisk", "With?question", "With!bang");
    CHECK_FALSE(is_valid_nick(input, 15));
}

TEST_CASE("is_valid_nick: illegal prefix", "[util]") {
    std::string input = GENERATE("$dollar", ":colon", "#channel", "&channel");
    CHECK_FALSE(is_valid_nick(input, 15));
}

TEST_CASE("is_valid_nick: exact length", "[util]") {
    CHECK(is_valid_nick("12345", 5));
}

TEST_CASE("is_valid_nick: overlength", "[util]") {
    CHECK_FALSE(is_valid_nick("123456", 5));
}

TEST_CASE("Lowercase map", "[util]") {
    std::unordered_map<std::string, int, NickHash, NickCompare> map = {{"asd", 5}, {"Fgh", 6}};

    CHECK(map.contains("asd"));
    CHECK(map.contains("ASD"));
    CHECK(map.contains("fgh"));
    CHECK(map.contains("FGH"));
    CHECK(map.contains("FgH"));

    REQUIRE(map.contains("asd"));
    CHECK(map["asd"] == 5);
    map["ASD"] = 6;
    CHECK(map["asd"] == 6);
}

TEST_CASE("Text chunks: simple", "[util]") {
    auto size = GENERATE(8, 4);
    auto chunks = text_chunks("1234", size) | std::ranges::to<std::vector<std::string_view>>();

    CHECK(chunks == std::vector<std::string_view>{"1234"});
}

TEST_CASE("Text chunks: single", "[util]") {
    auto input = GENERATE("1234", "1", "12345678");

    auto chunks = text_chunks(input, 8) | std::ranges::to<std::vector<std::string_view>>();

    CHECK(chunks.size() == 1);
}

TEST_CASE("Text chunks: ascii split", "[util]") {
    auto input = "12345678";

    auto chunks = text_chunks(input, 6) | std::ranges::to<std::vector<std::string_view>>();

    CHECK(chunks == std::vector<std::string_view>{"123456", "78"});
}

TEST_CASE("Text chunks: ascii split full", "[util]") {
    auto input = "12345678";

    auto chunks = text_chunks(input, 4) | std::ranges::to<std::vector<std::string_view>>();

    CHECK(chunks == std::vector<std::string_view>{"1234", "5678"});
}

TEST_CASE("Text chunks: ascii split space", "[util]") {
    auto input = "12345 678";

    auto chunks = text_chunks(input, 6) | std::ranges::to<std::vector<std::string_view>>();

    CHECK(chunks == std::vector<std::string_view>{"12345", "678"});
}

TEST_CASE("Text chunks: unicode split", "[util]") {
    auto input = "12345♥78";
    auto size = GENERATE(5,6,7);

    auto chunks = text_chunks(input, size) | std::ranges::to<std::vector<std::string_view>>();

    CHECK(chunks == std::vector<std::string_view>{"12345", "♥78"});
}

TEST_CASE("Text chunks: empty", "[util]") {
    auto chunks = text_chunks("", 5) | std::ranges::to<std::vector<std::string_view>>();

    CHECK(chunks == std::vector<std::string_view>{""});
}
