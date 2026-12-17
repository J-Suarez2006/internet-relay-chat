#ifndef CHANNEL_HPP
#define CHANNEL_HPP

#include "connection.hpp"

#include <string>
#include <sys/types.h>
#include <vector>
#include <cstdint>
#include <unordered_map>
#include <concepts>

enum class ChannelLifeTimeType : uint8_t
{
    STANDARD, SAFE
};

bool isValidChannelName(std::string_view channel_name);

struct ChannelUserState
{
    bool is_creator;
    bool is_operator;
    bool is_voice;
};

enum class ChannelFlagType : uint16_t
{
    NONE = 0,
    ANONYMOUS = 1,
    INVITE_ONLY = 1 << 1,
    MODERATED = 1 << 2,
    NO_OUTSIDE_MESSAGES = 1 << 3,
    QUIET = 1 << 4,
    PRIVATE = 1 << 5,
    SECRET = 1 << 6,
    SERVER_REOP = 1 << 7,
    TOPIC_SETTABLE_BY_OPERATOR_ONLY = 1 << 8,
};

class ChannelFlags
{
private:
    uint16_t m_flags;
public:
    constexpr ChannelFlags() : m_flags(0){}
    constexpr ChannelFlags(std::same_as<ChannelFlagType> auto... flags);

    constexpr void setFlag(ChannelFlagType flag);
    constexpr bool testFlag(ChannelFlagType flag);
    constexpr void clearFlag(std::same_as<ChannelFlagType> auto... flags);
    constexpr void clearAll();
};

struct Channel
{
    std::string name;

    bool support_modes;
    bool server_local;

    std::unordered_map<ConnectionID, ChannelUserState> user_info;
    ConnectionID channel_creator;

    //std::string password;
    unsigned int user_limit;

    ChannelFlags flags;
    // b, e, I flags not there yet

    std::string send_buffer;
};

#endif