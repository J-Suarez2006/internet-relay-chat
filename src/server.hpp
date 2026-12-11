#include <cstdint>
#include <cstdio>
#include <iostream>
#include <vector>
#include <stdexcept>
#include <iostream>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <format>
#include <unordered_map>
#include <queue>

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/epoll.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/wait.h>
#include <signal.h>
#include <unistd.h>
#include <netinet/in.h>
#include <unistd.h>
#include <asm-generic/socket.h>
#include <fcntl.h>

#include "parser.hpp"

inline void sigchld_handler(int s)
{
    (void)s; // quiet unused variable warning

    // waitpid() might overwrite errno, so we save and restore it:
    int saved_errno = errno;

    while(waitpid(-1, NULL, WNOHANG) > 0);

    errno = saved_errno;
}

// get sockaddr, IPv4 or IPv6:
inline void *get_in_addr(struct sockaddr *sa)
{
    if (sa->sa_family == AF_INET) {
        return &(((struct sockaddr_in*)sa)->sin_addr);
    }

    return &(((struct sockaddr_in6*)sa)->sin6_addr);
}

struct Connection
{
    int fd;
    std::string addr;

    std::string nick;
    std::string username;
    std::string realname;

    bool has_nick = false;
    bool has_username = false;
    bool has_realname = false;

    std::string recv_buffer;
    std::string send_buffer;
};

using ConnectionID = uint64_t;

class IRCServer
{
private:
    int acceptor_fd;
    int epoll_fd;

    /**
     * @note each connection is associated with a connection id. we will just increment an integer to determine
     * what the id for the next connection should be. we need to make sure that the connection id does not have
     * the same bits as the acceptor fd, because that will mess with the main epoll loop. when we register a connection
     * we will check if the next connection id has the same bits as the acceptor fd. if it does, we just increment the
     * integer again before registering the connection.
     */
    ConnectionID next_connection_id;

    std::unordered_map<ConnectionID, Connection> connections;
    std::unordered_map<std::string, ConnectionID> nicknames;

    std::queue<IRCMessage> messages;

    static constexpr char PORT[5] = "6667";
    static constexpr int MAX_CONNECTIONS = 64;
    static constexpr int MAX_BYTES_DRAINED_ON_READ_ATTEMPT {100};
    static constexpr int MAX_MESSAGES_SENT_PER_FD_EVENT {5};
    static constexpr int MAX_RECEIVE_BUFFER_DRAIN_ATTEMPTS_PER_CONNECTION {5};
    static constexpr int MAX_PROCESSED_MESSAGES_PER_LOOP {10};

    void disconnect(ConnectionID connection_id);

public:
    IRCServer();

    ~IRCServer();

    IRCServer(const IRCServer&) = delete;
    IRCServer operator=(const IRCServer&) = delete;

    IRCServer(const IRCServer&&) = delete;
    IRCServer operator=(const IRCServer&&) = delete;

    void acceptConnections();
    void handleEvents();

    /**
     * iterates through each connection and drains the receive buffers. to drain the receive 
     * buffer, you iterate through the receive buffer until you reach CRLF ("\r\n") and then parse the delimited message.
     * if the message is valid, put it in the messages queue. if it is invalid, put an error in the send buffer.
     * try to drain each receive buffer either until the buffer has no more valid messages or up to 
     * MAX_RECEIVE_BUFFER_DRAIN_ATTEMPTS_PER_CONNECTION times.
     * 
     * this function should not touch any sockets. 
     */
    void drainRecieveBuffers();

    /**
     * drains up to MAX_PROCESSED_MESSAGES_PER_LOOP messages from the messages queue queue and runs 
     * the server logic. this function should not touch any sockets. it should only touch send buffers.
     */
    void processMessages();

    // functions for each message
    void processPassMessage(const IRCMessage& message);
    void processNickMessage(const IRCMessage& message);
    void processUserMessage(const IRCMessage& message);
    void processPingMessage(const IRCMessage& message);
    void processPongMessage(const IRCMessage& message);
    void processQuitMessage(const IRCMessage& message);
    void processPrivMsgMessage(const IRCMessage& message);

    void run();
};
