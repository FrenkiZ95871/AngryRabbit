#pragma once
#include <boost/asio.hpp>
#include <boost/asio/ip/udp.hpp>
#include <cstdint>
#include <map>
#include <string>
#include <chrono>
#include <vector>
#include <functional>


// Типы пакетов протокола
enum class PacketType : uint8_t
{
    // Клиент -> Сервер
    CONNECT = 0, // подключение с ID
    POSITION = 1, // обновление позиции (на будущее)
    // Сервер -> Клиент
    WELCOME = 10, // подтверждение подключения
    WORLD = 11  // состояние мира (на будущее)
};

// Информация об игроке
struct Player
{
    uint32_t id = 0;
    float x = 0.f;
    float y = 0.f;
    float radius = 25.f;
    uint32_t score = 0;
    // Момент последнего пакета от игрока
    std::chrono::steady_clock::time_point lastSeen;
};

class Server
{
public:
    Server();

    // Запуск основного цикла
    void run();

private:
    // Приём пакетов
    void receive();

    // Обработка пакета CONNECT
    void handleConnect(uint32_t playerId, const boost::asio::ip::udp::endpoint& from);

    // Обработка пакета POSITION
    void handlePosition(uint32_t playerId, float x, float y);

    // Отправка пакета конкретному клиенту
    void sendTo(const std::vector<uint8_t>& data,
        const boost::asio::ip::udp::endpoint& to);

    // Рассылка состояния мира всем игрокам
    void broadcastWorld();

    // Отключение игроков, от которых долго нет пакетов
    void checkTimeouts();

    boost::asio::io_context ioContext;
    boost::asio::ip::udp::socket socket;
    boost::asio::ip::udp::endpoint remoteEndpoint;
    // Адрес сервера
    boost::asio::ip::udp::endpoint serverEndpoint;
    // Приёмный буфер
    std::vector<uint8_t> buffer;

    // Все игроки: ID -> данные
    std::map<uint32_t, Player> players;
    // Адреса клиентов для рассылки: ID -> endpoint
    std::map<uint32_t, boost::asio::ip::udp::endpoint> endpoints;

    // Таймер рассылки
    boost::asio::steady_timer broadcastTimer;
    // Интервал рассылки состояния мира
    static constexpr int kBroadcastMs = 50;
    // Через сколько секунд игрок считается отключённым
    static constexpr int kTimeoutSec = 10;
    // UDP-порт сервера
    static constexpr uint16_t kPort = 9003;
};

