#pragma once
#include <cstddef>
#include <expected>
#include <format>
#include <inplace_vector>
#include <iterator>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>

namespace xirc {
enum class MessageParseError {
    TooManyArguments,
    EmptyCommand,
};

inline std::string_view message_parse_error_to_string(const MessageParseError e) {
    switch (e) {
        case MessageParseError::TooManyArguments:
            return "Message contains too many arguments";
        case MessageParseError::EmptyCommand:
            return "Empty command";
    }
    return "Unknown error";
}

enum class Command {
    USER,
    NICK,
    NUMERIC,
    UNKNOWN,
};

struct MessageTagView {
    std::string_view name;
    std::string_view value;
};

class MessageTags : public std::ranges::view_interface<MessageTags> {
    public:
        class Iterator {
            public:
                using difference_type = std::ptrdiff_t;
                using value_type = MessageTagView;
                using iterator_concept = std::input_iterator_tag;

                Iterator() = default;
                explicit Iterator(std::string_view remaining);

                MessageTagView operator*() const;
                Iterator& operator++();
                void operator++(int);

                friend bool operator==(const MessageTags::Iterator& left, const MessageTags::Iterator& right);
                friend bool operator!=(const MessageTags::Iterator& left, const MessageTags::Iterator& right);

            private:
                std::string_view remaining_;
        };

        MessageTags() = default;
        explicit MessageTags(std::string_view tags);

        Iterator begin() const;
        Iterator end() const;

    private:
        std::string_view full_string;
};
}

template<>
inline constexpr bool std::ranges::enable_borrowed_range<xirc::MessageTags> = true;

namespace xirc {
struct Message;

/// A view over the parts of a message.
/// Only valid as long as the original message is valid.
struct MessageView {
    std::string_view tag_string;
    std::string_view prefix;
    std::string_view command_string;
    std::inplace_vector<std::string_view, 15> parameters;
    Command command;

    MessageTags tags_escaped() const {
        return MessageTags(this->tag_string);
    }

    /// Parse a message into a `MessageView`.
    /// The resulting `MessageView` must not outlive the original string.
    static std::expected<MessageView, MessageParseError> parse(std::string_view s);
};
Command command_from_string(std::string s);

bool operator==(const MessageTags::Iterator& left, const MessageTags::Iterator& right);
bool operator!=(const MessageTags::Iterator& left, const MessageTags::Iterator& right);

static_assert(std::input_iterator<MessageTags::Iterator>);
static_assert(std::ranges::input_range<MessageTags>);
static_assert(std::ranges::input_range<const MessageTags>);
static_assert(std::ranges::view<MessageTags>);
static_assert(std::ranges::borrowed_range<MessageTags>);
static_assert(std::ranges::borrowed_range<const MessageTags>);

struct Message {
    std::unordered_map<std::string, std::string> tags;
    std::string prefix;
    std::string command;
    std::inplace_vector<std::string, 15> parameters;

    static Message from_view(MessageView);

    std::string to_string() const;
};

std::string escape_tag_value(std::string_view raw);
void escape_tag_value(std::string_view raw, std::string& target);
std::string unescape_tag_value(std::string_view escaped);

const Message RPL_NEED_MORE_PARAMS = Message {
    .command = "461",
    .parameters = {"Not enough parameters"},
};
}

template<>
struct std::formatter<xirc::Message> {
    constexpr auto parse(std::format_parse_context& ctx) {
        return ctx.begin();
    }

    template<typename FormatContext>
    auto format(const xirc::Message& obj, FormatContext& ctx) const {
        auto out = ctx.out();
        if (!obj.tags.empty()) {
            std::format_to(out, "@");

            bool first = true;
            for (const auto& [key, value] : obj.tags) {
                // TODO: escaping
                std::format_to(out, "{}{}={}", first ? "" : ";", key, value);
                first = false;
            }
        }

        if (!obj.prefix.empty()) {
            std::format_to(out, " :{}", obj.prefix);
        }

        std::format_to(out, " {}", obj.command);

        for (auto& param : obj.parameters) {
            std::format_to(out, " {}", param);
        }
        return out;
    }
};
static_assert(std::formattable<xirc::Message, char>);

template<>
struct std::formatter<xirc::MessageTagView> {
        constexpr auto parse(std::format_parse_context& ctx) {
            return ctx.begin();
        }

        template<typename FormatContext>
        auto format(const xirc::MessageTagView& obj, FormatContext& ctx) const {
            return std::format_to(ctx.out(), "{}={}", obj.name, obj.value);
        }
};
static_assert(std::formattable<xirc::MessageTagView, char>);

template<>
inline constexpr bool std::enable_nonlocking_formatter_optimization<xirc::MessageTagView> = true;

template<>
struct std::formatter<xirc::MessageParseError> {
        constexpr auto parse(std::format_parse_context& ctx) {
            return ctx.begin();
        }

        template<typename FormatContext>
        auto format(const xirc::MessageParseError& obj, FormatContext& ctx) const {
            return std::format_to(ctx.out(), "{}", message_parse_error_to_string(obj));
        }
};
static_assert(std::formattable<xirc::MessageParseError, char>);

template<>
inline constexpr bool std::enable_nonlocking_formatter_optimization<xirc::MessageParseError> = true;
