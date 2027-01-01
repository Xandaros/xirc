#pragma once
#include "util.h"
#include <cstddef>
#include <expected>
#include <format>
#include <inplace_vector>
#include <iterator>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace xirc {

/// An error that can occur during message parsing.
enum class MessageParseError {
    /// More than 15 arguments were given.
    TooManyArguments,
    /// There is no command in the message.
    EmptyCommand,
};

/// Turn a `MessageParseError` into a human-readable string.
inline std::string_view message_parse_error_to_string(const MessageParseError e) {
    switch (e) {
        case MessageParseError::TooManyArguments:
            return "Message contains too many arguments";
        case MessageParseError::EmptyCommand:
            return "Empty command";
    }
    return "Unknown error";
}

/// Enum of recognised commands, numerics, and a variant for unknown commands.
enum class Command : uint8_t {
    USER,
    NICK,
    QUIT,
    /// Command is a numeric (3 digits).
    NUMERIC,
    /// Command is unknown.
    UNKNOWN,
};

/// A view over a message tag.
///
/// Does not own any data.
struct MessageTagView {
    /// The name of the tag.
    std::string_view name;

    /// The value of the tag in wire format (escaped).
    std::string_view value;
};

/// A range/view over the tags found in a message string.
///
/// Empty tags are skipped, but duplicate tags remain present.
///
/// Does not own any data.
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

        /// Construct a `MessageTags` from the tags part of a message. No leading @ should be present.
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

/// A view over the parts of a message string.
///
/// Does not own any data.
struct MessageView {
    /// The part of the string representing the tags, without the @.
    std::string_view tag_string;

    /// The part of the string representing the prefix, without the :.
    std::string_view prefix;

    /// The part of the string representing the command.
    std::string_view command_string;

    /// The part of the string representing the parameters, split into each parameter.
    std::inplace_vector<std::string_view, 15> parameters;

    /// The command as a `Command` enum.
    Command command;

    /// Returns a range/view over the tags with no unescaping.
    MessageTags tags_escaped() const {
        return MessageTags(this->tag_string);
    }

    /// Parse a message into a `MessageView`.
    ///
    /// The input string should be a single message, with no trailing CRLF.
    /// The resulting `MessageView` must not outlive the original string.
    static std::expected<MessageView, MessageParseError> parse(std::string_view s);
};

/// Get the `Command` enum for a given string.
///
/// Case insensitive.
Command command_from_string(std::string s);

bool operator==(const MessageTags::Iterator& left, const MessageTags::Iterator& right);
bool operator!=(const MessageTags::Iterator& left, const MessageTags::Iterator& right);

static_assert(std::input_iterator<MessageTags::Iterator>);
static_assert(std::ranges::input_range<MessageTags>);
static_assert(std::ranges::input_range<const MessageTags>);
static_assert(std::ranges::view<MessageTags>);
static_assert(std::ranges::borrowed_range<MessageTags>);
static_assert(std::ranges::borrowed_range<const MessageTags>);

/// An owned IRC message.
///
/// Used to construct messages before sending.
struct Message {
    /// The IRCv3 tags on the message in plain format (not escaped).
    std::unordered_map<std::string, std::string> tags;

    /// The prefix/source.
    std::string prefix;

    /// The command.
    std::string command;

    /// The parameters.
    std::inplace_vector<std::string, 15> parameters;

    /// Create a `Message` from an existing `MessageView`.
    ///
    /// Tags are unescaped and duplicate tags are deduplicated by keeping the last one.
    static Message from_view(MessageView);

    /// Create the string form of the message in the correct wire format.
    ///
    /// Returned string does not include CRLF.
    ///
    /// NB: No validation occurs! Can generate overlength messages and messages with invalid characters.
    /// If a parameter is forced to be trailing (e.g. because it contains a space), following parameters are ignored.
    std::string to_string() const;

    bool operator==(const Message& other) const {
        if (this->prefix != other.prefix) return false;
        if (this->command != other.command) return false;
        if (this->parameters != other.parameters) return false;
        if (this->tags != other.tags) return false;

        return true;
    }
};

/// Class to collect messages to be sent out to clients, usually in response to an incoming message.
class MessageResponse {
    public:
        using Messages_t = std::unordered_map<std::string, std::vector<Message>, NickHash, NickCompare>;

        /// Send a message to a given target.
        ///
        /// target may be a user or a channel
        /// If target is an empty string, equivalent to `send(Message)`
        void send(std::string target, Message message);

        /// Send a message to the session being responded to.
        void send(Message message) {
            this->send("", std::move(message));
        }

        /// Indicate that the session that is being responded to should be closed.
        void close() {
            this->should_close_ = true;
        }

        /// Retrieve the collected messages.
        const Messages_t& messages() const {
            return this->messages_;
        }

        /// Whether the session that is being responded to should be closed.
        bool should_close() const {
            return this->should_close_;
        }

    private:
        Messages_t messages_;
        bool should_close_ = false;
};

/// Escape a tag value, returning the result.
///
/// Input string must not contain any null-bytes.
std::string escape_tag_value(std::string_view raw);

/// Escape a tag value, appending the result to `target`.
void escape_tag_value(std::string_view raw, std::string& target);

/// Unescape a tag value, returning the result.
std::string unescape_tag_value(std::string_view escaped);
}

// For debugging only, not correct wire format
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
