#include "server.h"
#include <iostream>

int main()
{
    try
    {
        // Создаём сервер игры
        Server server;
        // Запускаем сервер
        server.run();
    }
    catch (const std::exception& e)
    {
        std::cerr << "Server error: "
            << e.what() << '\n';
        return 1;
    }
    return 0;
}
