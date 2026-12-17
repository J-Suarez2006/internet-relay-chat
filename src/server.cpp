#include "server.hpp"
#include "channel.hpp"
#include "parser.hpp"
#include <sys/epoll.h>

IRCServer::IRCServer()
    : next_connection_id(0)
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
    {
        std::cerr << "Error: could not get address info." << std::endl;
        std::exit(EXIT_FAILURE);
    }

    int yes = 1;
    struct addrinfo *p;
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
        {
            std::cerr << "Error: could not get acceptor socket file descriptor flags." << std::endl;
            std::exit(EXIT_FAILURE); 
        }
        
        if (fcntl(acceptor_fd, F_SETFL, flags | O_NONBLOCK) == -1)
        {
            std::cerr << "Error: could not set acceptor_fd to nonblocking mode." << std::endl;
            std::exit(EXIT_FAILURE);
        }

        if (setsockopt(
            acceptor_fd, 
            SOL_SOCKET, 
            SO_REUSEADDR, 
            &yes, 
            sizeof(int)
        ) == -1)
        {
            std::cerr << "Error: could not set acceptor socket options." << std::endl;
            std::exit(EXIT_FAILURE); 
        }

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
    {
        std::cerr << "Error: server could not bind." << std::endl;
        std::exit(EXIT_FAILURE); 
    }

    if (listen(acceptor_fd, MAX_CONNECTIONS) == -1)
    {
        std::cerr << "Error: server could not prepare to listen for connections." << std::endl;
        std::exit(EXIT_FAILURE); 
    }

    if ((epoll_fd = epoll_create1(EPOLL_CLOEXEC)) == -1)
    {
        std::cerr << "Error: could not create epoll file descriptor." << std::endl;
        std::exit(EXIT_FAILURE);
    }

    struct epoll_event *event = static_cast<struct epoll_event*>(std::malloc(sizeof(struct epoll_event)));
    event->events = EPOLLIN | EPOLLERR | EPOLLHUP;
    event->data.fd = acceptor_fd;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, acceptor_fd, event) == -1)
    {
        std::cerr << "Error: could not register acceptor socket to epoll file descriptor" << std::endl;
        std::exit(EXIT_FAILURE);
    }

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
    {
        std::cerr << "Error: sigaction." << std::endl;
        std::exit(EXIT_FAILURE);
    }
}

void IRCServer::disconnect(ConnectionID connection_id)
{
    if (!connections.contains(connection_id)) 
        return;

    if (connections[connection_id].has_nick)
        nicknames.erase(connections[connection_id].nick);

    std::cout << std::format("Disconnecting connection from {}.", connections[connection_id].addr) << std::endl;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_DEL, connections[connection_id].fd, nullptr) == -1)
    {
        std::cerr << "Error: could not remove file descriptor from epoll file descriptor." << std::endl;
        std::exit(EXIT_FAILURE);
    }

    close(connections[connection_id].fd);

    connections.erase(connection_id);
}

void IRCServer::acceptConnections()
{
    char address_info[INET6_ADDRSTRLEN];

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

        struct epoll_event *event = static_cast<struct epoll_event*>(std::malloc(sizeof(struct epoll_event)));
        event->events = EPOLLIN | EPOLLOUT | EPOLLERR | EPOLLHUP;

        // make sure that the connection id is not the same as the acceptor fd
        if ((next_connection_id ^ acceptor_fd) == 0) 
            next_connection_id++;

        ConnectionID connection_id = next_connection_id;
        event->data.u64 = connection_id;

        if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, event) == -1)
        {
            std::cerr << std::format(
                "Error: could not register client from address {} to epoll file descriptor.", address_info
            ) << std::endl;
            std::exit(EXIT_FAILURE);
        }

        connections[connection_id] = Connection{
            .fd = client_fd,
            .addr = std::string(address_info)
        };

        next_connection_id++;
    }
}

void IRCServer::handleEvents()
{
    std::array<char, MAX_BYTES_DRAINED_ON_READ_ATTEMPT> buffer;
    std::array<struct epoll_event, MAX_CONNECTIONS> epoll_events;

    int num_events = epoll_wait(epoll_fd, epoll_events.data(), MAX_CONNECTIONS, -1);
    if (num_events == -1)
    {
        std::cerr << strerror(errno) << std::endl;

        if (errno == EINTR) 
            return;

        std::exit(EXIT_FAILURE);
    }

    // iterate through each available file descriptor and handle the event
    for (int i = 0; i < num_events; ++i)
    {
        // for the acceptor - got a new connection
        if (epoll_events[i].data.fd == acceptor_fd)
        {
            acceptConnections();
            continue;
        }

        ConnectionID client_id = epoll_events[i].data.u64;

        // reading in from a file descriptor
        if (epoll_events[i].events & EPOLLIN)
        {
            buffer.fill(0);

            ssize_t bytes_read = recv(
                connections[client_id].fd,
                buffer.data(),
                MAX_BYTES_DRAINED_ON_READ_ATTEMPT,
                0
            );

            if (bytes_read == -1)
            {
                if (errno == ECONNRESET || errno == ETIMEDOUT)
                {
                    disconnect(client_id);
                    continue;
                }
                else if (errno != EWOULDBLOCK && errno != EAGAIN)
                {
                    std::cerr << "Error: could not read from socket" << std::endl;
                    std::exit(EXIT_FAILURE);
                }
            }
            else if (bytes_read == 0) 
            {
                disconnect(client_id);
                continue;
            }
            else 
            {
                connections[client_id].recv_buffer += std::string(buffer.data());
            }

        }

        // writing to a file descriptor
        if (epoll_events[i].events & EPOLLOUT)
        {
            if (connections[client_id].send_buffer == "") continue;
            
            int messages_sent {0};
            int str_pos {0};

            while (
                str_pos + 1 < connections[client_id].send_buffer.size() && 
                messages_sent < MAX_MESSAGES_SENT_PER_FD_EVENT
            )
            {
                if (connections[client_id].send_buffer.substr(str_pos, DELIMITER_LENGTH) == DELIMITER)
                {
                    // get the substring from the beginning to the CRLF, try to process it
                    std::string message = connections[client_id].send_buffer.substr(0, str_pos + DELIMITER_LENGTH);
                    connections[client_id].send_buffer.erase(0, str_pos + DELIMITER_LENGTH);

                    ssize_t bytes_sent = send(
                        connections[client_id].fd,
                        message.data(),
                        message.size(),
                        0
                    );

                    if (bytes_sent == -1)
                    {
                        std::cout << strerror(errno) << std::endl;
                        if (errno == ECONNRESET)
                        {
                            disconnect(client_id);
                            continue;
                        }

                        std::cerr << "Error: could not send message through socket." << std::endl;
                        std::exit(EXIT_FAILURE);
                    }

                    
                    messages_sent++;
                    str_pos = 0;
                    continue;
                }

                str_pos++;
            }
        }

        // file descriptor hangup
        if (epoll_events[i].events & EPOLLHUP)
        {
            disconnect(client_id);
            continue;
        }
    }
}

void IRCServer::drainRecieveBuffers()
{
    for (auto& [c_id, connection] : connections)
    {
        int messages_drained {0};
        int str_pos {0};

        while (
            str_pos + 1 < connection.recv_buffer.size() && 
            messages_drained < MAX_RECEIVE_BUFFER_DRAIN_ATTEMPTS_PER_CONNECTION
        )
        {
            if (connection.recv_buffer.substr(str_pos, 2) == DELIMITER)
            {
                std::cout << c_id << ":" << connection.recv_buffer << std::endl;
                // get the substring from the beginning to the CRLF, try to process it
                std::string message = connection.recv_buffer.substr(0, str_pos);
                connection.recv_buffer.erase(0, str_pos + DELIMITER_LENGTH);

                std::cout << c_id << ":" << connection.recv_buffer << std::endl;

                std::string error;
                auto irc_message = parseMessage(
                    message, 
                    c_id, 
                    error
                );

                // handle error
                if (!irc_message.has_value())
                {
                    connection.send_buffer += error + "\r\n";
                }
                else 
                {
                    messages.push(irc_message.value());
                }

                messages_drained++;
                str_pos = 0;
                continue;
            }

            str_pos++;
        }
    }
}

void IRCServer::processNickMessage(const IRCMessage &message)
{
    if (message.parameters.empty())
    {
        connections[message.sender_id].send_buffer += "Error: no nickname given\r\n";
        return;
    }
    else if (nicknames.contains(message.parameters[0]))
    {
        connections[message.sender_id].send_buffer += std::format(
            "Error: nickname \'{}\' is already in use!\r\n", message.parameters[0]
        );
        return;
    }

    nicknames[message.parameters[0]] = message.sender_id;
    connections[message.sender_id].has_nick = true;
    connections[message.sender_id].nick = message.parameters[0];
}

void IRCServer::processUserMessage(const IRCMessage &message)
{
    if (message.parameters.size() < 4)
    {
        connections[message.sender_id].send_buffer +=
        "Error: not enough parameters. Usage of USER command is \'USER <user> <mode> <unused> <realname>\'.\r\n";
        return;
    }
    else if (connections[message.sender_id].registered)
    {
        connections[message.sender_id].send_buffer +=
        "Error: already registered.\r\n";
        return;
    }

    connections[message.sender_id].registered = true;
    connections[message.sender_id].username = message.parameters[0];
    connections[message.sender_id].realname = message.parameters[3];
}

void IRCServer::processPingMessage(const IRCMessage &message)
{
    if (message.parameters.empty())
    {
        connections[message.sender_id].send_buffer += "Error: no origin\r\n";
        return;
    } 

    connections[message.sender_id].send_buffer += std::format("PONG {}\r\n", message.parameters[0]);
}

void IRCServer::processPrivMsgMessage(const IRCMessage &message)
{
    if (message.parameters.size() < 2)
    {
        connections[message.sender_id].send_buffer += 
        "Error: not enough parameters. Usage of PRIVMSG command is \'PRIVMSG <msgtarget> <text to be sent>\'.\r\n";
        return;
    }
    else if (!nicknames.contains(message.parameters[0]) || !connections.contains(nicknames[message.parameters[0]]))
    {
        connections[message.sender_id].send_buffer += std::format(
            "Error: user with nickname \'{}\' could not be found!\r\n", message.parameters[0]
        );
        return;
    }
    else if (!connections[message.sender_id].registered || !connections[message.sender_id].has_nick)
    {
        connections[message.sender_id].send_buffer += 
        "Error: must register nick and username before sending PRIVMSG.\r\n";
        return;
    }

    connections[nicknames[message.parameters[0]]].send_buffer += 
    std::format(
        ":{}!{}@{} PRIVMSG {} {}\r\n", 
        connections[message.sender_id].nick,
        connections[message.sender_id].username,
        connections[message.sender_id].addr,
        message.parameters[0],
        message.parameters[1]
    );
}

void IRCServer::processQuitMessage(const IRCMessage &message)
{
    auto &connection = connections[message.sender_id];

    for (
        auto it = connection.joined_channels.begin();
        it != connection.joined_channels.end(); 
        ++it
    )
    {
        if (!channels.contains(*it))
        {
            connection.joined_channels.erase(it);
            --it;
        }

        channels[*it].send_buffer += "QUIT msg placeholder\r\n";
    }

    connection.quit_flag = true;
}

// channel management functions
void IRCServer::processJoinMessage(const IRCMessage &message)
{
    auto &connection = connections[message.sender_id];

    if (message.parameters.size() < 1)
    {
        connection.send_buffer += "Error: not enough parameters. Usage: JOIN <channel name>.\r\n";
        return;
    }

    auto &channel_name = message.parameters[0];

    for (auto& connection_channel_name : connection.joined_channels)
    {
        if (channel_name == connection_channel_name)
        {
            connection.send_buffer += std::format("Already joined channel {}\r\n", connection_channel_name);
            return;
        }
    }

    if (!channels.contains(channel_name))
    {
        // create a chann el
        channels[channel_name] = Channel
        {
            .name = channel_name,
            .channel_creator = message.sender_id,
        };

        channels[channel_name].user_info[message.sender_id] = ChannelUserState
        {
            .is_creator = true,
            .is_operator = true
        };

        connection.joined_channels.push_back(channel_name);

        return;
    }


    channels[channel_name].user_info[message.sender_id] = ChannelUserState
    {
        .is_creator = false,
        .is_operator = false
    };

    connection.joined_channels.push_back(channel_name);
}

void IRCServer::processPartMessage(const IRCMessage &message)
{
    auto &connection = connections[message.sender_id];

    if (message.parameters.size() < 1)
    {
        connection.send_buffer += "Error: not enough parameters. Usage: PART <channel name>\r\n";
        return;
    }

    for (auto it = connection.joined_channels.begin(); it != connection.joined_channels.end(); ++it)
    {
        if (*it == message.parameters[1]) 
        {
            channels[*it].send_buffer += std::format("a user left\r\n");
            channels[*it].user_info.erase(message.sender_id);
            connection.joined_channels.erase(it);
            return;
        }
    }
        
    connection.send_buffer += std::format("Error: connection is not in a channel called {}\r\n", message.parameters[1]);
}

void IRCServer::processModeMessage(const IRCMessage &message)
{
    
}

void IRCServer::processTopicMessage(const IRCMessage &message)
{

}

void IRCServer::processListMessage(const IRCMessage &message)
{
    if (channels.empty())
    {
        connections[message.sender_id].send_buffer += "No channels available!\r\n";
        return;
    }

    std::string send_message = "Available channels:\n";

    for (const auto& [channel_name, channel] : channels)
        send_message += (channel_name + "\n");

    send_message += "\r\n";

    connections[message.sender_id].send_buffer += send_message;
}

void IRCServer::processNamesMessage(const IRCMessage &message)
{

}

void IRCServer::processMessages()
{
    for (int i = 0; i < MAX_PROCESSED_MESSAGES_PER_LOOP; ++i)
    {
        if (messages.empty())
            return;

        IRCMessage message = messages.front();
        messages.pop();

        if (!connections.contains(message.sender_id)) 
            continue;

        switch(message.command_type)
        {
            case IRCCommandType::NICK:
            processNickMessage(message);
            break;

            case IRCCommandType::USER:
            processUserMessage(message);
            break;

            case IRCCommandType::PASS:

            break;
            
            case IRCCommandType::PING:
            processPingMessage(message);
            break;
            
            case IRCCommandType::PONG:
            break;
            
            case IRCCommandType::PRIVMSG:
            processPrivMsgMessage(message);

            break;
            case IRCCommandType::QUIT:
            processQuitMessage(message);
            break;

            // channel management
            case IRCCommandType::JOIN:
            processJoinMessage(message);
            break;

            case IRCCommandType::PART:
            processPartMessage(message);
            break;

            case IRCCommandType::MODE:
            processModeMessage(message);
            break;

            case IRCCommandType::TOPIC:
            processTopicMessage(message);
            break;

            case IRCCommandType::LIST:
            processListMessage(message);
            break;

            case IRCCommandType::NAMES:
            //processNamesMessage(message);
            break;
        }
    }
}

void IRCServer::handleChannels()
{
    for (auto& [channel_name, channel] : channels)
    {
        for (const auto& [connection_id, user_state] : channel.user_info)
        {
            if (!connections.contains(connection_id))
            {       
                channel.user_info.erase(connection_id);
                continue;
            }

            connections[connection_id].send_buffer += channel.send_buffer;
        }

        channel.send_buffer.clear();
    }
}

void IRCServer::removeQuitUsers()
{
    for (auto& [connection_id, connection] : connections)
    {
        if (connection.quit_flag)
        {
            if (epoll_ctl(epoll_fd, EPOLL_CTL_DEL, connection.fd, nullptr) == -1)
            {
                std::cerr << "Error: epoll delete." << std::endl;
                std::exit(EXIT_FAILURE); 
            }

            close(connection.fd);
        }
    }
}

void IRCServer::run()
{
    while (true)
    {
        handleEvents();  

        drainRecieveBuffers();

        processMessages();  
        
        handleChannels();

        removeQuitUsers();
    }
}

IRCServer::~IRCServer()
{
    close(acceptor_fd);

    for (auto& [connection_id, connection] : connections)
    {
        close(connection.fd);
    }
}