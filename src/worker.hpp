#ifndef WORKER_HPP
#define WORKER_HPP

#include "message-queue.hpp"
#include "server.hpp"

#include <thread>

class Worker
{
private:
    MessageQueue* message_queue;
    IRCServer* server;

    std::jthread m_thread;

};

#endif