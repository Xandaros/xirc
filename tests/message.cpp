#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <format>
#include "message.h"

using namespace xirc;

TEST_CASE("MessageView parser: Simple message", "[parser]") {
    auto mv = MessageView::parse("PING :a3f2");

    REQUIRE(mv);
    REQUIRE(mv->command_string == "PING");
    REQUIRE(mv->parameters.size() == 1);
    CHECK(mv->parameters[0] == "a3f2");
}

TEST_CASE("MessageView parser: Multiple arguments", "[parser]") {
    auto input = GENERATE("USER username 0 * :Real Name",
                          "   USER    username   0   *    :Real Name");
    auto mv = MessageView::parse(input);

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 4);
    CHECK(mv->parameters[0] == "username");
    CHECK(mv->parameters[1] == "0");
    CHECK(mv->parameters[2] == "*");
    CHECK(mv->parameters[3] == "Real Name");
}

TEST_CASE("MessageView parser: Trailing argument initial colon", "[parser]") {
    auto mv = MessageView::parse("PRIVMSG #somechan ::)");

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 2);
    CHECK(mv->parameters[1] == ":)");
}

TEST_CASE("MessageView parser: Trailing argument repeated space", "[parser]") {
    auto mv = MessageView::parse("PRIVMSG #somechan :a   b");

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 2);
    CHECK(mv->parameters[1] == "a   b");
}

TEST_CASE("MessageView parser: Trailing argument trailing space", "[parser]") {
    auto mv = MessageView::parse("PRIVMSG #somechan :abc  ");

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 2);
    CHECK(mv->parameters[1] == "abc  ");
}

TEST_CASE("MessageView parser: Empty argument", "[parser]") {
    auto mv = MessageView::parse("NICK :");

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 1);
    CHECK(mv->parameters[0] == "");
}

TEST_CASE("MessageView parser: With prefix", "[parser]") {
    auto input = GENERATE(":somenick!~someuser@somehost NICK newnick",
                          "   :somenick!~someuser@somehost    NICK newnick");
    auto mv = MessageView::parse(input);

    REQUIRE(mv);
    CHECK(mv->prefix == "somenick!~someuser@somehost");
    CHECK(mv->command_string == "NICK");
}

TEST_CASE("MessageView parser: With tag", "[parser]") {
    auto input = GENERATE("@+abc;+efg=3 :somenick!~someuser@somehost NICK newnick",
                          "    @+abc;+efg=3     :somenick!~someuser@somehost NICK newnick");
    auto mv = MessageView::parse(input);

    REQUIRE(mv);
    CHECK(mv->tag_string == "+abc;+efg=3");
    CHECK(mv->prefix == "somenick!~someuser@somehost");
    CHECK(mv->command_string == "NICK");
}

TEST_CASE("MessageView parser: Empty tag", "[parser]") {
    // Technically disallowed by the spec
    auto mv = MessageView::parse("@ QUIT");

    REQUIRE(mv);
    CHECK(mv->tag_string == "");
    CHECK(mv->command_string == "QUIT");
}

TEST_CASE("MessageView parser: Tag iterator", "[parser]") {
    auto input = GENERATE("@+abc;+def=5 QUIT",
                          "@+abc;;+def=5 QUIT",
                          "@+abc;+def=5; QUIT",
                          "@+abc;;+def=5; QUIT");
    auto mv = MessageView::parse(input);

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
    auto mv = MessageView::parse("@abc=def=ghj QUIT");

    REQUIRE(mv);

    auto tags = mv->tags_escaped();
    auto it = tags.begin();

    REQUIRE(it != tags.end());
    CHECK((*it).name == "abc");
    CHECK((*it).value == "def=ghj");
    CHECK(++it == tags.end());
}

TEST_CASE("MessageView parser: Tags remain escaped", "[parser]") {
    auto mv = MessageView::parse("@+abc=qwe\\:h\\sn QUIT");

    REQUIRE(mv);
    CHECK(mv->tag_string == "+abc=qwe\\:h\\sn");

    auto tags = mv->tags_escaped();
    auto it = tags.begin();
    REQUIRE(it != tags.end());

    CHECK((*it).value == "qwe\\:h\\sn");
}

TEST_CASE("MessageView parser: Empty command", "[parser]") {
    auto input = GENERATE("", "   ", ":prefix", "@tag", "@tag :prefix", "@tag :prefix ");
    auto mv = MessageView::parse(input);

    REQUIRE(!mv);
    CHECK(mv.error() == MessageParseError::EmptyCommand);
}

TEST_CASE("MessageView parser: 15 arguments with trailing", "[parser]") {
    auto mv = MessageView::parse("005 someone A B C D E F G H I J K L M :are supported");

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 15);
    CHECK(mv->parameters[14] == "are supported");
}

TEST_CASE("MessageView parser: Too many arguments", "[parser]") {
    auto mv = MessageView::parse("005 someone A B C D E F G H I J K L M N :are supported");

    REQUIRE(!mv);
    CHECK(mv.error() == MessageParseError::TooManyArguments);
}

TEST_CASE("MessageView parser: 15 arguments", "[parser]") {
    auto input = GENERATE("005 someone A B C D E F G H I J K L M N",
                          "005 someone A B C D E F G H I J K L M N ");
    auto mv = MessageView::parse(input);

    REQUIRE(mv);
    REQUIRE(mv->parameters.size() == 15);
    CHECK(mv->parameters[14] == "N");
}

TEST_CASE("MessageView parser: Command enum known", "[parser]") {
    auto input = GENERATE("NICK asd", "nick asd", "nIcK asd");
    auto mv = MessageView::parse(input);

    REQUIRE(mv);
    CHECK(mv->command == Command::NICK);
}

TEST_CASE("MessageView parser: Command enum unknown", "[parser]") {
    auto mv = MessageView::parse("GFEYUFH asd");

    REQUIRE(mv);
    CHECK(mv->command == Command::UNKNOWN);
}

TEST_CASE("MessageView parser: Command enum numeric", "[parser]") {
    auto mv = MessageView::parse("001 asd");

    REQUIRE(mv);
    CHECK(mv->command == Command::NUMERIC);
}

//-----------------

TEST_CASE("Message formatter: Command only", "[format]") {
    Message message{
        .command = "QUIT",
    };

    CHECK(message.to_string() == "QUIT");
}

TEST_CASE("Message formatter: Simple message", "[format]") {
    Message message{
        .command = "PING",
        .parameters = {"a3f2"}
    };

    std::string str = message.to_string();

    CHECK(str == "PING a3f2");
}

TEST_CASE("Message formatter: With prefix", "[format]") {
    Message message{
        .prefix = "prefix",
        .command = "PING",
        .parameters = {"a3f2"}
    };

    std::string str = message.to_string();

    CHECK(str == ":prefix PING a3f2");
}

TEST_CASE("Message formatter: With tags", "[format]") {
    Message message{
        .tags = {{"asd", ""}, {"qwe", "rty"}},
        .command = "PING",
        .parameters = {"a3f2"}
    };

    std::string str = message.to_string();
    auto mv = MessageView::parse(str);
    REQUIRE(mv);

    bool asd_found = false;
    bool qwe_found = false;

    for (auto [name, value] : mv->tags_escaped()) {
        if (name == "asd") {
            CHECK_FALSE(asd_found);
            asd_found = true;
            CHECK(value == "");
        } else if (name == "qwe") {
            CHECK_FALSE(qwe_found);
            qwe_found = true;
            CHECK(value == "rty");
        } else {
            FAIL(std::format("Unknown tag: {}", name));
        }
    }

    CHECK(asd_found);
    CHECK(qwe_found);
}

TEST_CASE("Message formatter: With tag and prefix", "[format]") {
    Message message{
        .tags = {{"asd", ""}},
        .prefix = "prefix",
        .command = "PING",
        .parameters = {"a3f2"}
    };

    std::string str = message.to_string();

    CHECK(str == "@asd :prefix PING a3f2");
}

TEST_CASE("Message formatter: With tag escape", "[format]") {
    Message message{
        .tags = {{"qwe", "asd\\; fgh\r\njkl"}},
        .command = "PRIVMSG",
        .parameters = {"#somechan", "A very important message"}
    };

    CHECK(message.to_string() == "@qwe=asd\\\\\\:\\sfgh\\r\\njkl PRIVMSG #somechan :A very important message");
}

TEST_CASE("Message formatter: With trailing", "[format]") {
    Message message{
        .command = "PRIVMSG",
        .parameters = {"#somechan", "A very important message"}
    };

    CHECK(message.to_string() == "PRIVMSG #somechan :A very important message");
}

TEST_CASE("Message formatter: With empty", "[format]") {
    Message message{
        .command = "PRIVMSG",
        .parameters = {"#somechan", ""}
    };

    CHECK(message.to_string() == "PRIVMSG #somechan :");
}

TEST_CASE("Message formatter: With initial colon", "[format]") {
    Message message{
        .command = "PRIVMSG",
        .parameters = {"#somechan", ":D"}
    };

    CHECK(message.to_string() == "PRIVMSG #somechan ::D");
}

TEST_CASE("Message from_view") {
    std::string input = "@asd=qw\\se :fgh PRIVMSG #irc :Hello there!";
    auto mv = MessageView::parse(input);
    REQUIRE(mv);
    Message mes = Message::from_view(*mv);
    CHECK(mes.to_string() == input);
}

TEST_CASE("Message from_view: duplicate tags") {
    std::string input = "@asd=a;asd=b :fgh PRIVMSG #irc :Hello there!";
    auto mv = MessageView::parse(input);
    REQUIRE(mv);
    Message mes = Message::from_view(*mv);
    REQUIRE(mes.tags.size() == 1);
    CHECK(mes.tags["asd"] == "b");
}

TEST_CASE("Tag escaping: direct") {
    std::string input = "asd\\; fgh\r\njkl";

    CHECK(escape_tag_value(input) == "asd\\\\\\:\\sfgh\\r\\njkl");
}

TEST_CASE("Tag escaping: append") {
    std::string input = "asd\\; fgh\r\njkl";
    std::string output = "qwe";

    escape_tag_value(input, output);

    CHECK(output == "qweasd\\\\\\:\\sfgh\\r\\njkl");
}

TEST_CASE("Tag unescaping") {
    std::string tag_value = "asd\\\\\\:\\sfgh\\r\\njkl\\i\\";

    CHECK(unescape_tag_value(tag_value) == "asd\\; fgh\r\njkli");
}

TEST_CASE("Tag unescaping: empty string") {
    CHECK(unescape_tag_value("") == "");
}
