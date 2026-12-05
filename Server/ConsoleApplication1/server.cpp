#include "server.h"
#include <iostream>
#include <cmath>
#include <cstring>
#include <algorithm>

Server::Server()
    : socket(ioContext),
    buffer(1024),
    broadcastTimer(ioContext)
{
    // Открытие UDP-сокета на порту 9003
    socket.open(boost::asio::ip::udp::v4());
    serverEndpoint = boost::asio::ip::udp::endpoint(
        boost::asio::ip::udp::v4(), kPort
    );
    socket.bind(serverEndpoint);
}

// РАЗБОР ПАКЕТА И ДИСПЕТЧЕРИЗАЦИЯ
void Server::receive()
{
    socket.async_receive_from(
        boost::asio::buffer(buffer),
        remoteEndpoint,
        [this](const boost::system::error_code& error, std::size_t bytes)
        {
            if (!error && bytes >= 5)
            {
                // Первый байт — тип пакета
                uint8_t type = buffer[0];
                // Дальше — ID игрока
                uint32_t playerId = 0;
                std::memcpy(&playerId, buffer.data() + 1, sizeof(playerId));

                if (type == static_cast<uint8_t>(PacketType::CONNECT))
                {
                    handleConnect(playerId, remoteEndpoint);
                }
                else if (type == static_cast<uint8_t>(PacketType::POSITION)
                    && bytes >= 13)
                {
                    // x и y идут сразу после ID
                    float x = 0.f;
                    float y = 0.f;
                    std::memcpy(&x, buffer.data() + 5, sizeof(x));
                    std::memcpy(&y, buffer.data() + 9, sizeof(y));
                    handlePosition(playerId, x, y);
                }
            }
            // Слушаем следующий пакет
            receive();
        }
    );
}

// ПОДКЛЮЧЕНИЕ ИГРОКА
void Server::handleConnect(uint32_t playerId,
    const boost::asio::ip::udp::endpoint& from)
{
    // Если игрок уже есть — просто обновляем адрес
    if (players.find(playerId) == players.end())
    {
        Player p;
        p.id = playerId;
        p.x = 2500.f;
        p.y = 2500.f;
        p.lastSeen = std::chrono::steady_clock::now();
        players[playerId] = p;

        std::cout << "Player connected! ID: "
            << playerId << " ("
            << from.address().to_string()
            << ':' << from.port() << ")\n";
    }
    endpoints[playerId] = from;

    // Отправляем приветственный пакет
    std::vector<uint8_t> packet;
    packet.push_back(static_cast<uint8_t>(PacketType::WELCOME));
    uint32_t id = playerId;
    packet.insert(packet.end(),
        reinterpret_cast<const uint8_t*>(&id),
        reinterpret_cast<const uint8_t*>(&id) + sizeof(id));
    sendTo(packet, from);
}

// ОБНОВЛЕНИЕ ПОЗИЦИИ ИГРОКА
void Server::handlePosition(uint32_t playerId, float x, float y)
{
    auto it = players.find(playerId);
    if (it != players.end())
    {
        it->second.x = x;
        it->second.y = y;
        it->second.lastSeen = std::chrono::steady_clock::now();
    }
}

// ОТПРАВКА ПАКЕТА
void Server::sendTo(const std::vector<uint8_t>& data,
    const boost::asio::ip::udp::endpoint& to)
{
    socket.async_send_to(
        boost::asio::buffer(data),
        to,
        [](const boost::system::error_code& error, std::size_t)
        {
            if (error)
            {
                std::cerr << "Send error: "
                    << error.message() << '\n';
            }
        }
    );
}

// РАССЫЛКА СОСТОЯНИЯ МИРА ВСЕМ ИГРОКАМ
void Server::broadcastWorld()
{
    // Пакет: тип | число игроков | (id, x, y, radius, score) x N
    std::vector<uint8_t> packet;
    packet.push_back(static_cast<uint8_t>(PacketType::WORLD));

    uint16_t count = static_cast<uint16_t>(
        std::min(players.size(), size_t(UINT16_MAX))
        );
    const uint8_t* countBytes =
        reinterpret_cast<const uint8_t*>(&count);
    packet.insert(packet.end(), countBytes, countBytes + sizeof(count));

    for (const auto& [id, p] : players)
    {
        const uint8_t* pid = reinterpret_cast<const uint8_t*>(&p.id);
        packet.insert(packet.end(), pid, pid + sizeof(p.id));

        const uint8_t* px = reinterpret_cast<const uint8_t*>(&p.x);
        packet.insert(packet.end(), px, px + sizeof(p.x));

        const uint8_t* py = reinterpret_cast<const uint8_t*>(&p.y);
        packet.insert(packet.end(), py, py + sizeof(p.y));

        const uint8_t* pr = reinterpret_cast<const uint8_t*>(&p.radius);
        packet.insert(packet.end(), pr, pr + sizeof(p.radius));

        const uint8_t* sc = reinterpret_cast<const uint8_t*>(&p.score);
        packet.insert(packet.end(), sc, sc + sizeof(p.score));
    }

    for (const auto& [id, ep] : endpoints)
    {
        sendTo(packet, ep);
    }
}

// ОТСЛЕЖИВАНИЕ ОТКЛЮЧЕНИЙ
void Server::checkTimeouts()
{
    auto now = std::chrono::steady_clock::now();
    for (auto it = players.begin(); it != players.end();)
    {
        auto seconds = std::chrono::duration_cast<std::chrono::seconds>(
            now - it->second.lastSeen
            ).count();
        if (seconds > kTimeoutSec)
        {
            std::cout << "Player disconnected! ID: "
                << it->first << '\n';
            endpoints.erase(it->first);
            it = players.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

// ЗАПУСК ИГРЫ
// ЗАПУСК ИГРЫ
void Server::run()
{
    std::cout << "Server started on port " << kPort << '\n';
    receive();

    // Цикл рассылки: каждые 50 мс отправляем мир
    std::function<void()> broadcastLoop = [this, &broadcastLoop]()
    {
        broadcastTimer.expires_after(std::chrono::milliseconds(kBroadcastMs));
        broadcastTimer.async_wait([this, &broadcastLoop](
            const boost::system::error_code& error)
            {
                if (!error)
                {
                    broadcastWorld();
                    checkTimeouts();
                    broadcastLoop();
                }
            });
    };
    broadcastLoop();

    ioContext.run();
}
