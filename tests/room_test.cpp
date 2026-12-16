#include <gtest/gtest.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <thread>
#include <netchat/server.hpp>
#include <chrono>

std::string inbuff{};
std::string outbuff{};
constexpr int PORT = 8080;

bool recvall(int sock, char *buff, int length)
{
    int received = 0;
    while (received < length)
    {
        ssize_t n = ::recv(sock, buff + received, length - received, 0);
        if (n <= 0)
        {
            return false;
        }
        received += n;
    }
    return true;
}

void received_thread(int sock)
{
    uint32_t len = 0;
    bool yes = recvall(sock, reinterpret_cast<char *>(&len), 4);
    ASSERT_GT(yes, 0) << "Error recvall";
    uint32_t len_host = ntohl(len);
    ASSERT_LT(len_host, 1024 * 1024) << "out of MAX_BUFF";

    std::string message(len_host, '\0');
    yes = recvall(sock, message.data(), len_host);
    ASSERT_GT(yes, 0) << "Error recvall";

    std::cout << message << '\n';
}

std::string pack(const char *data)
{
    std::string name(data);
    uint32_t lenname = htonl(name.size());
    const char *ptr = reinterpret_cast<const char *>(&lenname);
    std::string namepacket(ptr, 4);
    namepacket.append(name);
    return namepacket;
}
using namespace netchat;
TEST(RoomTests, JoinAddsClient)
{
    server srv(8080);
    std::thread th(&server::run, &srv);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    UniqueFd fd_client(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    ASSERT_GE(fd_client.get(), 0) << "Error socket(fd_client)";
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    std::cout << "Connecting.........\n";
    int n = ::connect(fd_client.get(), reinterpret_cast<sockaddr *>(&addr), sizeof(addr));
    std::cout << "Connected\n";
    ASSERT_GE(n, 0) << "error connect";
    received_thread(fd_client.get());
    std::cout << "MARK: greeting read\n";
    std::string name_with_prefix = pack("dmitriy");
    ssize_t sent = 0;
    while (sent < name_with_prefix.size())
    {
        ssize_t bytes = ::send(fd_client.get(), name_with_prefix.data() + sent, name_with_prefix.size() - sent, 0);
        ASSERT_GT(bytes, 0) << "Error connection with server.";
        sent += bytes;
    }

    std::cout << "MARK: name sent\n";
    std::string command = pack("/create cs2room");
    sent = 0;
    while (sent < command.size())
    {
        ssize_t bytes = ::send(fd_client.get(), command.data() + sent, command.size() - sent, 0);
        ASSERT_GE(bytes, 0) << "Error connection with server.";
        sent += bytes;
    }
    std::cout << "MARK: command sent\n";
    received_thread(fd_client.get());
    int val = srv.helper_for_tests("cs2room");
    ASSERT_GT(val, 0) << "Google test create cs2room failed";
    th.detach();
}
