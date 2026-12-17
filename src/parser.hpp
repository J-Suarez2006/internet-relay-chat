#ifndef PARSER_HPP
#define PARSER_HPP

#include <string>
#include <array>
#include <optional>
#include <sstream>
#include <vector>
#include <cstdint>
#include <format>

enum class IRCCommandType 
{
    NICK, USER, PASS, PING, PONG, QUIT, PRIVMSG,
    JOIN, PART, MODE, TOPIC, LIST, NAMES
};

/**
 * @note an IRC message has 3 parts: an optional prefix, a command type, and up to 15 parameters
 * all are separated by spaces.
*/
struct IRCMessage
{
    std::optional<std::string> prefix;
    IRCCommandType command_type;
    std::vector<std::string> parameters;

    uint64_t sender_id;
};

std::optional<IRCCommandType> getCommandType(
    std::string_view command, 
    std::string& error_message
);

std::optional<IRCMessage> parseMessage(
    const std::string& message, 
    uint64_t sender_id, 
    std::string& error_message
);

#endif