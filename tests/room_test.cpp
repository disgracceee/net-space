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

using namespace netchat;

bool connect_support(int sock, sockaddr_in &addr){
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);

    int n = ::connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if(n != 0){
        return false;
    }
    return true;
}

int create_sock_and_connect(UniqueFd &sock_Unique){
    UniqueFd temp(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    if(temp.get() < 0){
        perror("Error socket(::socket)");
        return -1;
    }
    sock_Unique = std::move(temp);
    sockaddr_in addr{};
    if(!connect_support(sock_Unique.get(), addr)){
        std::cerr << "Error connect(::connect)\n";
        return -2;
    }
    return 0;
}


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

int received_message(int sock)
{
    uint32_t len = 0;
    bool yes = recvall(sock, reinterpret_cast<char *>(&len), 4);
    if(!yes){
        return -2;
    }
    uint32_t len_host = ntohl(len);
    if(len_host > 1024*1024){
        std::cerr << "out of MAX_BUFF(received_message)\n";
        return -1;
    }
    std::string message(len_host, '\0');
    yes = recvall(sock, message.data(), len_host);
    if(!yes){
        std::cerr << "Error protocol(received_message)\n";
        return -2;
    }

    std::cout << message << '\n';
    return 0;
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
TEST(RoomTests, JoinAddsClient)
{
    server srv(PORT);
    std::thread th(&server::run, &srv);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    UniqueFd fd_client;
    int cr = create_sock_and_connect(fd_client);
    ASSERT_EQ(cr, 0) << "create_sock_and_connect failed, code = " << cr;
    std::cout << "Connected\n";
    int re = received_message(fd_client.get());
    ASSERT_EQ(re, 0) << "received_message failed, code = " << re;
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
        ASSERT_GT(bytes, 0) << "Error connection with server.\n";
        sent += bytes;
    }
    std::cout << "MARK: command sent\n";
    re = received_message(fd_client.get());
    ASSERT_EQ(re, 0) << "received_message failed, code = " << re;
    int val = srv.helper_for_tests("cs2room");
    ASSERT_GT(val, 0) << "Google test create cs2room failed";
    th.detach();
}