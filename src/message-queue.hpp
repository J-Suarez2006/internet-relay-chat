#ifndef MESSAGE_QUEUE_HPP
#define MESSAGE_QUEUE_HPP

#include "parser.hpp"

#include <queue>
#include <mutex>
#include <condition_variable>

class MessageQueue
{
private:
    std::queue<IRCMessage> m_queue;
    std::mutex m_mutex;
    std::condition_variable m_empty;
    bool shutdown;

public:
    MessageQueue();

    ~MessageQueue();

    MessageQueue(const MessageQueue& other) = delete;
    MessageQueue operator=(const MessageQueue& other) = delete;

    MessageQueue(const MessageQueue&& other) = delete;
    MessageQueue operator=(const MessageQueue&& other) = delete;

    void enqueue(IRCMessage message);
    bool dequeue(IRCMessage& message);
};

#endif