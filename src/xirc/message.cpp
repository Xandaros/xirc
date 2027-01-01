#include "message.h"
#include "util.h"
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <expected>
#include <inplace_vector>
#include <ranges>
#include <string_view>

namespace xirc {
std::expected<MessageView, MessageParseError> MessageView::parse(std::string_view s) {
    MessageView ret{};

    auto split = std::views::split(s, ' ');
    auto cursor = split.begin();
    std::string_view current;

    auto next = [&]{
        auto ret = cursor;
        do {
            if (cursor == split.end()) return std::string_view();
            ret = cursor;
            cursor++;
        } while (std::string_view(*ret) == "");
        return std::string_view(*ret);
    };

    current = next();
    if (current.starts_with('@')) {
        ret.tag_string = current.substr(1);
        current = next();
    }

    if (current.starts_with(':')) {
        ret.prefix = current.substr(1);
        current = next();
    }

    if (current == "") {
        return std::unexpected(MessageParseError::EmptyCommand);
    }
    ret.command_string = current;

    ret.command = command_from_string(std::string(current));

    for (auto it = cursor; it != split.end(); ++it) {
        if (std::string_view(*it) == "") continue;
        if (ret.parameters.size() >= 15) {
            return std::unexpected(MessageParseError::TooManyArguments);
        }
        if (std::string_view(*it).starts_with(':')) {
            ret.parameters.push_back(std::string_view(it.base() + 1, s.end()));
            break;
        }
        ret.parameters.push_back(std::string_view(*it));
    }

    return ret;
}

Command command_from_string(std::string s) {
    to_irc_lower(s);

    if (std::ranges::all_of(s, [](unsigned char c){return std::isdigit(c);})) {
        return Command::NUMERIC;
    }

    if (s == "user") {
        return Command::USER;
    } else if (s == "nick") {
        return Command::NICK;
    } else if (s == "quit") {
        return Command::QUIT;
    }

    return Command::UNKNOWN;
}

MessageTags::Iterator::Iterator(std::string_view remaining) : remaining_(remaining) {}

MessageTagView MessageTags::Iterator::operator*() const {
    std::size_t end = this->remaining_.find(';');
    auto tag = this->remaining_.substr(0, end);
    auto equals = tag.find('=');
    auto name = tag.substr(0, equals);
    std::string_view value;
    if (equals != std::string_view::npos) {
        value = tag.substr(equals + 1);
    }
    return MessageTagView{
        .name = name,
        .value = value,
    };
}

MessageTags::Iterator& MessageTags::Iterator::operator++() {
    do {
        std::size_t end = this->remaining_.find(';');
        if (end == std::string_view::npos) {
            this->remaining_ = std::string_view{};
            break;
        } else {
            this->remaining_ = this->remaining_.substr(end + 1);
        }
    } while (this->remaining_.find(';') == 0);
    return *this;
}

void MessageTags::Iterator::operator++(int) {
    ++*this;
}

MessageTags::Iterator MessageTags::begin() const {
    return MessageTags::Iterator(this->full_string);
}

MessageTags::Iterator MessageTags::end() const {
    return MessageTags::Iterator(std::string_view{});
}

MessageTags::MessageTags(std::string_view tags) : full_string(tags) {}

bool operator==(const MessageTags::Iterator& left, const MessageTags::Iterator& right) {
    return left.remaining_ == right.remaining_;
}

bool operator!=(const MessageTags::Iterator& left, const MessageTags::Iterator& right) {
    return left.remaining_ != right.remaining_;
}

Message Message::from_view(MessageView view) {
    Message ret{
        .prefix = std::string(view.prefix),
        .command = std::string(view.command_string),
    };

    for (auto tag : view.tags_escaped()) {
        ret.tags.insert_or_assign(std::string(tag.name), unescape_tag_value(tag.value));
    }

    for (auto param : view.parameters) {
        ret.parameters.push_back(std::string(param));
    }

    return ret;
}

std::string Message::to_string() const {
    std::string ret;

    if (!this->tags.empty()) {
        ret.push_back('@');
        
        bool first = true;
        for (const auto& [name, value] : this->tags) {
            if (!first) {
                ret.push_back(';');
            }
            first = false;
            ret.append(name);
            if (!value.empty()) {
                ret.push_back('=');
                escape_tag_value(value, ret);
            }
        }

        ret.push_back(' ');
    }

    if (!this->prefix.empty()) {
        ret.push_back(':');
        ret.append(this->prefix);
        ret.push_back(' ');
    }

    ret.append(this->command);

    if (!this->parameters.empty()) {
        for (const auto& param : this->parameters) {
            ret.push_back(' ');

            bool trailing_found = false;
            if (param.empty() || param.starts_with(':') || param.contains(' ')) {
                trailing_found = true;
                ret.push_back(':');
            }
            ret.append(param);

            if (trailing_found) {
                // If a parameter contains a space, is empty, or starts with a colon, it has to be the last parameter
                // Any remaining parameters will be skipped, as they cannot legally be included in the message
                break;
            }
        }
    }

    return ret;
}

void MessageResponse::send(std::string target, Message message) {
    auto [it, _] = this->messages_.try_emplace(std::move(target));

    it->second.push_back(std::move(message));
}

void escape_tag_value(std::string_view raw, std::string& buffer) {
    // TODO: Handle invalid characters (like \0)
    for (auto c : raw) {
        switch (c) {
            case ';':
                buffer.append("\\:");
                continue;
            case ' ':
                buffer.append("\\s");
                continue;
            case '\\':
                buffer.append("\\\\");
                continue;
            case '\r':
                buffer.append("\\r");
                continue;
            case '\n':
                buffer.append("\\n");
                continue;
            default:
                buffer.push_back(c);
                continue;
        }
    }
}

std::string escape_tag_value(std::string_view raw) {
    std::string buffer;
    buffer.reserve(raw.length());
    escape_tag_value(raw, buffer);
    return buffer;
}

std::string unescape_tag_value(std::string_view escaped) {
    std::string ret;
    ret.reserve(escaped.length());

    auto it = escaped.begin();
    while (it != escaped.end()) {
        if (*it != '\\') {
            ret.push_back(*it++);
            continue;
        }

        it++;

        if (it == escaped.end()) {
            // backslash at the end - just drop the backslash
            break;
        }

        char c = *it++;
        switch (c) {
            case ':':
                ret.push_back(';');
                continue;
            case 's':
                ret.push_back(' ');
                continue;
            case '\\':
                ret.push_back('\\');
                continue;
            case 'r':
                ret.push_back('\r');
                continue;
            case 'n':
                ret.push_back('\n');
                continue;
            default:
                // Unknown escape sequence - just drop the backslash
                ret.push_back(c);
                continue;
        }
    }

    return ret;
}
}
