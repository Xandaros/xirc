#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include "message.h"

TEST_CASE("MessageView parser: Simple message", "[parser]") {
    auto mv = xirc::MessageView::parse("PING :a3f2");

    REQUIRE(mv);
    REQUIRE(mv->command_string == "PING");
    REQUIRE(mv->parameters.size() == 1);
    CHECK(mv->parameters[0] == "a3f2");
}

TEST_CASE("MessageView parser: Multiple arguments", "[parser]") {
    auto input = GENERATE("USER username 0 * :Real Name",
                          "   USER    username   0   *    :Real Name");
    auto mv = xirc::MessageView::parse(input);

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 4);
    CHECK(mv->parameters[0] == "username");
    CHECK(mv->parameters[1] == "0");
    CHECK(mv->parameters[2] == "*");
    CHECK(mv->parameters[3] == "Real Name");
}

TEST_CASE("MessageView parser: Trailing argument initial colon", "[parser]") {
    auto mv = xirc::MessageView::parse("PRIVMSG #somechan ::)");

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 2);
    CHECK(mv->parameters[1] == ":)");
}

TEST_CASE("MessageView parser: Trailing argument repeated space", "[parser]") {
    auto mv = xirc::MessageView::parse("PRIVMSG #somechan :a   b");

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 2);
    CHECK(mv->parameters[1] == "a   b");
}

TEST_CASE("MessageView parser: Trailing argument trailing space", "[parser]") {
    auto mv = xirc::MessageView::parse("PRIVMSG #somechan :abc  ");

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 2);
    CHECK(mv->parameters[1] == "abc  ");
}

TEST_CASE("MessageView parser: Empty argument", "[parser]") {
    auto mv = xirc::MessageView::parse("NICK :");

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 1);
    CHECK(mv->parameters[0] == "");
}

TEST_CASE("MessageView parser: With prefix", "[parser]") {
    auto input = GENERATE(":somenick!~someuser@somehost NICK newnick",
                          "   :somenick!~someuser@somehost    NICK newnick");
    auto mv = xirc::MessageView::parse(input);

    REQUIRE(mv);
    CHECK(mv->prefix == "somenick!~someuser@somehost");
    CHECK(mv->command_string == "NICK");
}

TEST_CASE("MessageView parser: With tag", "[parser]") {
    auto input = GENERATE("@+abc;+efg=3 :somenick!~someuser@somehost NICK newnick",
                          "    @+abc;+efg=3     :somenick!~someuser@somehost NICK newnick");
    auto mv = xirc::MessageView::parse(input);

    REQUIRE(mv);
    CHECK(mv->tag_string == "+abc;+efg=3");
    CHECK(mv->prefix == "somenick!~someuser@somehost");
    CHECK(mv->command_string == "NICK");
}

TEST_CASE("MessageView parser: Empty tag", "[parser]") {
    // Technically disallowed by the spec
    auto mv = xirc::MessageView::parse("@ QUIT");

    REQUIRE(mv);
    CHECK(mv->tag_string == "");
    CHECK(mv->command_string == "QUIT");
}

TEST_CASE("MessageView parser: Tag iterator", "[parser]") {
    auto input = GENERATE("@+abc;+def=5 QUIT",
                          "@+abc;;+def=5 QUIT",
                          "@+abc;+def=5; QUIT",
                          "@+abc;;+def=5; QUIT");
    auto mv = xirc::MessageView::parse(input);

    REQUIRE(mv);

    auto tags = mv->tags_escaped();
    auto it = tags.begin();

    REQUIRE(it != tags.end());
    CHECK((*it).name == "+abc");
    CHECK((*it).value == "");
    ++it;
    REQUIRE(it != tags.end());
    CHECK((*it).name == "+def");
    CHECK((*it).value == "5");
    ++it;
    CHECK(it == tags.end());
}

TEST_CASE("MessageView parser: Tag value with =", "[parser]") {
    auto mv = xirc::MessageView::parse("@abc=def=ghj QUIT");

    REQUIRE(mv);

    auto tags = mv->tags_escaped();
    auto it = tags.begin();

    REQUIRE(it != tags.end());
    CHECK((*it).name == "abc");
    CHECK((*it).value == "def=ghj");
    CHECK(++it == tags.end());
}

TEST_CASE("MessageView parser: Tags remain escaped", "[parser]") {
    auto mv = xirc::MessageView::parse("@+abc=qwe\\:h\\sn QUIT");

    REQUIRE(mv);
    CHECK(mv->tag_string == "+abc=qwe\\:h\\sn");

    auto tags = mv->tags_escaped();
    auto it = tags.begin();
    REQUIRE(it != tags.end());

    CHECK((*it).value == "qwe\\:h\\sn");
}

TEST_CASE("MessageView parser: Empty command", "[parser]") {
    auto input = GENERATE("", "   ", ":prefix", "@tag", "@tag :prefix", "@tag :prefix ");
    auto mv = xirc::MessageView::parse(input);

    REQUIRE(!mv);
    CHECK(mv.error() == xirc::MessageParseError::EmptyCommand);
}

TEST_CASE("MessageView parser: 15 arguments with trailing", "[parser]") {
    auto mv = xirc::MessageView::parse("005 someone A B C D E F G H I J K L M :are supported");

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 15);
    CHECK(mv->parameters[14] == "are supported");
}

TEST_CASE("MessageView parser: Too many arguments", "[parser]") {
    auto mv = xirc::MessageView::parse("005 someone A B C D E F G H I J K L M N :are supported");

    REQUIRE(!mv);
    CHECK(mv.error() == xirc::MessageParseError::TooManyArguments);
}

TEST_CASE("MessageView parser: 15 arguments", "[parser]") {
    auto input = GENERATE("005 someone A B C D E F G H I J K L M N",
                          "005 someone A B C D E F G H I J K L M N ");
    auto mv = xirc::MessageView::parse(input);

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 15);
    CHECK(mv->parameters[14] == "N");
}

TEST_CASE("MessageView parser: Command enum known", "[parser]") {
    auto input = GENERATE("NICK asd", "nick asd", "nIcK asd");
    auto mv = xirc::MessageView::parse(input);

    REQUIRE(mv);
    CHECK(mv->command == xirc::Command::NICK);
}

TEST_CASE("MessageView parser: Command enum unknown", "[parser]") {
    auto mv = xirc::MessageView::parse("GFEYUFH asd");

    REQUIRE(mv);
    CHECK(mv->command == xirc::Command::UNKNOWN);
}

TEST_CASE("MessageView parser: Command enum numeric", "[parser]") {
    auto mv = xirc::MessageView::parse("001 asd");

    REQUIRE(mv);
    CHECK(mv->command == xirc::Command::NUMERIC);
}
