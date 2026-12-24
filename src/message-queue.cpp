#include "message-queue.hpp"
#include "parser.hpp"
#include <mutex>

MessageQueue::MessageQueue()
{
    shutdown = false;
}

MessageQueue::~MessageQueue()
{
    shutdown = true;
    m_empty.notify_all();
}

void MessageQueue::enqueue(IRCMessage message)
{
    std::unique_lock<std::mutex> lock(m_mutex);

    m_queue.push(message);

    lock.unlock();

    m_empty.notify_one();
}

bool MessageQueue::dequeue(IRCMessage& message)
{
    std::unique_lock<std::mutex> lock(m_mutex);

    m_empty.wait(lock, [this]() -> bool {return !m_queue.empty() || shutdown;});

    if (shutdown)
        return false;

    message = std::move(m_queue.front());
    m_queue.pop();

    lock.unlock();

    return true;
}