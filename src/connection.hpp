#ifndef CONNECTION_HPP
#define CONNECTION_HPP

#include <string>
#include <cstdint>
#include <vector>

/**
 * @struct our struct for connections. possible consideration - turn this into a class, and then
 * make the send and receive buffers private. we might want to encapsulate the ability to read and write from 
 * the send/receive buffers, especially if we are going to do multithreading. there will likely be a mutex for the send buffer
 * and a mutex for the receive buffer
 */
struct alignas(64) Connection
{
    int fd;
    std::string addr;

    std::vector<std::string> joined_channels;

    std::string nick;
    std::string username;
    std::string realname;

    bool has_nick = false;
    bool registered = false;
    bool quit_flag = false;

    std::string recv_buffer;
    std::string send_buffer;
};

using ConnectionID = uint64_t;

#endif