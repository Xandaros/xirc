#pragma once
#include <string_view>

namespace xirc::numeric {
    constexpr std::string_view RPL_WELCOME = "001";
    constexpr std::string_view RPL_YOURHOST = "002";
    constexpr std::string_view RPL_CREATED = "003";
    constexpr std::string_view RPL_MYINFO = "004";
    constexpr std::string_view RPL_ISUPPORT = "005";

    constexpr std::string_view RPL_LUSERCLIENT = "251";
    constexpr std::string_view RPL_LUSERNAME = "255";

    constexpr std::string_view RPL_MOTD = "372";
    constexpr std::string_view RPL_MOTDSTART = "375";
    constexpr std::string_view RPL_ENDOFMOTD = "376";

    constexpr std::string_view ERR_UNKNOWNERROR = "400";
    constexpr std::string_view ERR_INPUTTOOLONG = "417";
    constexpr std::string_view ERR_UNKNOWNCOMMAND = "421";
    constexpr std::string_view ERR_NOMOTD = "422";
    constexpr std::string_view ERR_NONICKNAMEGIVEN = "431";
    constexpr std::string_view ERR_ERRONEOUSNICKNAME = "432";
    constexpr std::string_view ERR_NICKNAMEINUSE = "433";
    constexpr std::string_view ERR_NEEDMOREPARAMS = "461";
    constexpr std::string_view ERR_ALREADYREGISTERED = "462";
}
