#include <cstdio>
#include <iostream>
#include <vector>
#include <stdexcept>
#include <iostream>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <format>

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

static constexpr char PORT[5] = "6667";
static constexpr int MAX_CONNECTIONS = 64;
static constexpr int MAX_DATA_SIZE = 1024;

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

    std::string recv_buffer;
    std::string send_buffer;
};

class IRCServer
{
private:
    int acceptor_fd;
    int epoll_fd;

public:
    IRCServer();

    ~IRCServer();

    IRCServer(const IRCServer&) = delete;
    IRCServer operator=(const IRCServer&) = delete;

    IRCServer(const IRCServer&&) = delete;
    IRCServer operator=(const IRCServer&&) = delete;

    void acceptConnections();
    void handleEvents();

    void run();
};
