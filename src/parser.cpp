#include "parser.hpp"
#include <optional>


std::optional<IRCCommandType> getCommandType(
    std::string_view command, 
    std::string& error_message
)
{
    if (command == "NICK")
    {
        return IRCCommandType::NICK;
    }
    else if (command == "USER")
    {
        return IRCCommandType::USER;
    }
    else if (command == "PASS")
    {
        return IRCCommandType::PASS;
    }
    else if (command == "PING")
    {
        return IRCCommandType::PING;
    }
    else if (command == "PONG")
    {
        return IRCCommandType::PONG;
    }
    else if (command == "QUIT")
    {
        return IRCCommandType::QUIT;
    }
    else if (command == "PRIVMSG")
    {
        return IRCCommandType::PRIVMSG;
    }
    else if (command == "JOIN")
    {
        return IRCCommandType::JOIN;
    }
    else if (command == "PART")
    {
        return IRCCommandType::PART;
    }
    else if (command == "MODE")
    {
        return IRCCommandType::MODE;
    }
    else if (command == "TOPIC")
    {
        return IRCCommandType::TOPIC;
    }
    else if (command == "LIST")
    {
        return IRCCommandType::LIST;
    }
    else if (command == "NAMES")
    {
        return IRCCommandType::NAMES;
    }

    error_message = std::format("Error: \'{}\' is not a valid command type!", command);
    return std::nullopt;
}

std::optional<IRCMessage> parseMessage(
    const std::string& message, 
    uint64_t sender_id,
    std::string& error_message
)
{
    std::string accumulator = "";
    accumulator.reserve(10);

    std::vector<std::string> tokens;
    tokens.reserve(17);

    for (int i = 0; i < message.size(); ++i)
    {
        if (message[i] == ' ' && accumulator != "")
        {
            tokens.push_back(accumulator);
            accumulator.clear();
            continue;
        }
        else if (message[i] == ':' && !tokens.empty())
        {
            while (i < message.size()) 
            {
                accumulator += message[i];
                ++i;
            }
            break;
        }

        accumulator += message[i];
    }

    tokens.push_back(accumulator);

    if (tokens.size() == 0)
    {
        error_message = "Error: IRC message is empty.";
        return std::nullopt;
    }

    IRCMessage irc_message;

    // if the first character of the first token is a colon, it is a prefix
    if (tokens[0][0] == ':')
    {
        if (tokens.size() == 1)
        {
            error_message = "Error: IRC message has no command.";
            return std::nullopt;
        }

        irc_message.prefix = tokens[0];

        auto command_type = getCommandType(tokens[1], error_message);
        if (!command_type.has_value())
        {
            return std::nullopt;
        }
        irc_message.command_type = command_type.value();

        irc_message.parameters.reserve(15);
        irc_message.sender_id = sender_id;
        
        if (tokens.size() >= 3)
        {
            for (auto it = tokens.begin() + 2; it != tokens.end(); ++it)
            {
                irc_message.parameters.push_back(*it);
            }
        }

    }
    // if there is no prefix, then the first token must be the command type
    else 
    {
        irc_message.prefix = std::nullopt;
        auto command_type = getCommandType(tokens[0], error_message);
        if (!command_type.has_value())
        {
            return std::nullopt;
        }
        irc_message.command_type = command_type.value();

        if (tokens.size() >= 2)
        {
            for (auto it = tokens.begin() + 1; it != tokens.end(); ++it)
            {
                irc_message.parameters.push_back(*it);
            }
        }

        irc_message.sender_id = sender_id;
    }
    
    return irc_message;
}