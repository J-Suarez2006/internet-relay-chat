#include "server.hpp"
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdexcept>
#include <string>
#include <sys/epoll.h>
#include <sys/socket.h>

IRCServer::IRCServer()
{
    struct addrinfo hints, *serv_info;

    std::memset(&hints, 0, sizeof(struct addrinfo));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    int status = getaddrinfo(
        nullptr, 
        PORT,
        &hints,
        &serv_info
    );
    
    if (status != 0)
        throw std::runtime_error("Error: could not get address info.\n");

    int yes = 1;
    struct addrinfo* p;
    for (p = serv_info; p != nullptr; p = p->ai_next)
    {
        acceptor_fd = socket(
            p->ai_family, 
            p->ai_socktype, 
            p->ai_protocol
        );

        if (acceptor_fd == -1)
        {
            std::cerr << "Error: could not create acceptor_fd socket.\n";
            continue;            
        }

        int flags = fcntl(acceptor_fd, F_GETFL, 0);

        if (flags == -1)
            throw std::runtime_error("Error: could not get acceptor_fd flags\n");

        if (fcntl(acceptor_fd, F_SETFL, flags | O_NONBLOCK) == -1)
            throw std::runtime_error("Error: could not set acceptor_fd to be nonblocking.\n");

        if (setsockopt(
            acceptor_fd, 
            SOL_SOCKET, 
            SO_REUSEADDR, 
            &yes, 
            sizeof(int)
        ) == -1)
            throw std::runtime_error("Error: could not set acceptor_fd socket options.\n");

        if (bind(
            acceptor_fd,
            p->ai_addr,
            p->ai_addrlen
        ) == -1)
        {
            close(acceptor_fd);
            std::cerr << "Error: server could not bind.\n";
            continue;
        }

        break;
    }

    freeaddrinfo(serv_info);

    if (p == nullptr)
        throw std::runtime_error("Error: server could not bind.\n");

    if (listen(acceptor_fd, MAX_CONNECTIONS) == -1)
        throw std::runtime_error("Error: server could not prepare to listen for connections.\n");

    if ((epoll_fd = epoll_create1(EPOLL_CLOEXEC)) == -1)
        throw std::runtime_error("Error: could not create epoll file descriptor.\n");

    struct sigaction sig_action;

    sig_action.sa_handler = [](int s) -> void
    {
        (void)s; 

        int saved_errno = errno;

        while(waitpid(-1, NULL, WNOHANG) > 0);

        errno = saved_errno;
    };
    sigemptyset(&sig_action.sa_mask);
    sig_action.sa_flags = SA_RESTART;

    if (sigaction(SIGCHLD, &sig_action, nullptr) == -1)
        throw std::runtime_error("Error: sigaction.\n");
}

void IRCServer::acceptConnections()
{
    static char address_info[INET6_ADDRSTRLEN];

    std::cout << "accepting connectoins" << std::endl;
    while (true)
    {
        struct sockaddr_storage client_addr;
        socklen_t client_len = sizeof(client_addr);

        int client_fd = accept4(
            acceptor_fd, 
            (struct sockaddr*)&client_addr, 
            &client_len,
            SOCK_CLOEXEC | SOCK_NONBLOCK
        );

        if (client_fd == -1)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                break;
            else if (errno == EINTR)
                continue;

            std::cerr << "Error: could not accept client.\n";
            break;
        }

        inet_ntop(
            client_addr.ss_family, 
            get_in_addr((struct sockaddr*)&client_addr), 
            address_info, 
            INET6_ADDRSTRLEN
        );

        std::cout << std::format("Server got connection from {}.\n", address_info) << std::endl;

        struct epoll_event* event = static_cast<struct epoll_event*>(std::malloc(sizeof(struct epoll_event)));
        event->events = EPOLLIN | EPOLLOUT | EPOLLERR | EPOLLHUP;
        event->data.ptr = new Connection{
            .fd = client_fd,
            .addr = std::string(address_info)
        };

        if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, event) == -1)
            throw std::runtime_error("Error: could not register client to epoll file descriptor.\n");
    }
}

void IRCServer::run()
{
    char buffer[MAX_DATA_SIZE];
    struct epoll_event epoll_events[MAX_CONNECTIONS];

    while (true)
    {
        std::cout << "accepting connections" << std::endl;
        acceptConnections();
        
        std::cout << "epoll wait" << std::endl;
        int num_events = epoll_wait(epoll_fd, epoll_events, MAX_CONNECTIONS, 1000);
        if (num_events == -1)
        {
            if (errno == EINTR) 
                continue;

            throw std::runtime_error("Error: epoll_wait.\n");
        }

        std::cout << "events" << std::endl;

        for (int i = 0; i < num_events; ++i)
        {
            Connection* client_connection = static_cast<Connection*>(epoll_events[i].data.ptr);

            if (epoll_events[i].events & EPOLLIN)
            {
                ssize_t bytes_read = recv(
                    client_connection->fd,
                    buffer,
                    MAX_DATA_SIZE,
                    0
                );

                if (bytes_read == -1)
                {
                    if (errno != EWOULDBLOCK && errno != EAGAIN)
                    {
                        throw std::runtime_error("Error: could not read from socket");
                    }
                }
                else if (bytes_read == 0) 
                {
                    std::cout << std::format("Disconnecting connection from {}.", client_connection->addr) << std::endl;
                    if (epoll_ctl(epoll_fd, EPOLL_CTL_DEL, client_connection->fd, nullptr) == -1)
                    {
                        throw std::runtime_error("Error: could not remove file descriptor from epoll file descriptor.\n");
                    }
                    continue;
                }
                else 
                {
                    client_connection->recv_buffer += std::string(buffer);
                    client_connection->send_buffer += std::string(buffer);
                }

            }

            if (epoll_events[i].events & EPOLLOUT)
            {
                std::string message = client_connection->send_buffer + '\0';
                ssize_t bytes_sent = send(
                    client_connection->fd, 
                    message.data(), 
                    message.size(),
                    0
                );

                if (bytes_sent == -1)
                {
                    throw std::runtime_error("Error: could not send message through socket.\n");
                }

                client_connection->send_buffer.clear();
            }

            if (epoll_events[i].events & EPOLLHUP)
            {
                std::cout << std::format("Disconnecting connection from {}.1", client_connection->addr) << std::endl;
                if (epoll_ctl(epoll_fd, EPOLL_CTL_DEL, client_connection->fd, nullptr) == -1)
                {
                    throw std::runtime_error("Error: could not remove file descriptor from epoll file descriptor.\n");
                }
                continue;
            }
        }
    }
}

IRCServer::~IRCServer()
{
    close(acceptor_fd);
}