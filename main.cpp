#include "server.hpp"

#include <iostream>
int main()
{
    try
    {
        std::cout << "hi" << std::endl;
        IRCServer server;
        server.run();
    }
    catch (std::runtime_error& excpt)
    {
        std::cerr << excpt.what() << "\n";
    }
}