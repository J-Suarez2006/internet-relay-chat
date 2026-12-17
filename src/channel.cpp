#include "channel.hpp"
#include <concepts>

bool isValidChannelName(std::string_view channel_name)
{
    if (!(
        channel_name[0] == '&' //|| channel_name[0] == '#' ||
        //channel_name[0] == '+' || channel_name[0] == '!'
    ))
        return false;


    for (char c : channel_name)
        if (c == ' ' || c == '\a' || c == ',')
            return false;

    return true;
}

constexpr ChannelFlags::ChannelFlags(std::same_as<ChannelFlagType> auto... flags)
{
    (... , setFlag(flags));
}

constexpr void ChannelFlags::setFlag(ChannelFlagType flag)
{
    m_flags |= static_cast<uint16_t>(flag); 
}
