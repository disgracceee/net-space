#include <gtest/gtest.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <thread>
#include <netchat/server.hpp>
#include <chrono>

constexpr int PORT = 8080;

using namespace netchat;

class RoomServerTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        srv_ = std::make_unique<server>(PORT);
        th_ = std::thread(&server::run, srv_.get());
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    void TearDown() override
    {
        if (srv_)
        {
            srv_->stop();
        }
        if (th_.joinable())
        {
            th_.join();
        }
    }

    std::unique_ptr<server> srv_;
    std::thread th_;
};

bool connect_support(int sock, sockaddr_in &addr, int PORT)
{
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);

    int n = ::connect(sock, reinterpret_cast<sockaddr *>(&addr), sizeof(addr));
    if (n != 0)
    {
        return false;
    }
    return true;
}

int create_sock_and_connect(UniqueFd &sock_Unique, int PORT)
{
    UniqueFd temp(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    if (temp.get() < 0)
    {
        perror("Error socket(::socket)");
        return -1;
    }
    sock_Unique = std::move(temp);
    sockaddr_in addr{};
    if (!connect_support(sock_Unique.get(), addr, PORT))
    {
        std::cerr << "Error connect(::connect)\n";
        return -2;
    }
    return 0;
}

bool recvall(int sock, char *buff, size_t length)
{
    size_t received = 0;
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

bool send_message(int sock, const char *data, size_t length)
{
    size_t sent = 0;
    while (sent < length)
    {
        ssize_t n = ::send(sock, data + sent, length - sent, 0);
        if (n > 0)
        {
            sent += n;
            continue;
        }
        else if (n == 0)
        {
            return false;
        }
        else if (n < 0)
        {
            return false;
        }
    }
    return true;
}

int received_message(int sock, std::string *out = nullptr)
{
    uint32_t len = 0;
    bool yes = recvall(sock, reinterpret_cast<char *>(&len), 4);
    if (!yes)
    {
        return -2;
    }
    uint32_t len_host = ntohl(len);
    if (len_host > 1024 * 1024)
    {
        std::cerr << "out of MAX_BUFF(received_message)\n";
        return -1;
    }
    std::string message(len_host, '\0');
    yes = recvall(sock, message.data(), len_host);
    if (!yes)
    {
        std::cerr << "Error protocol(received_message)\n";
        return -2;
    }
    if (out)
    {
        out->clear();
        out->append(message);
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
TEST_F(RoomServerTest, ClientCreateRoom)
{
    UniqueFd fd_client;
    int cr = create_sock_and_connect(fd_client, PORT);
    ASSERT_EQ(cr, 0) << "create_sock_and_connect failed, code = " << cr;
    std::cout << "Connected\n";
    int re = received_message(fd_client.get());
    ASSERT_EQ(re, 0) << "received_message failed, code = " << re;
    std::cout << "MARK: greeting read\n";
    std::string name_with_prefix = pack("dmitriy");
    size_t sent = 0;
    while (sent < name_with_prefix.size())
    {
        ssize_t bytes = ::send(fd_client.get(), name_with_prefix.data() + sent, name_with_prefix.size() - sent, 0);
        ASSERT_GT(bytes, 0) << "Error connection with server.";
        sent += bytes;
    }
    std::cout << "MARK: name sent\n";
    re = received_message(fd_client.get());
    ASSERT_EQ(re, 0) << "received_message failed, code = " << re;
    std::cout << "MARK: greeting read\n";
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
    int val = srv_->helper_for_tests_find_room("cs2room");
    ASSERT_GT(val, 0) << "Google test create cs2room failed";
}

TEST_F(RoomServerTest, ClientJoinRoom)
{
    UniqueFd fd_client1;
    int cr1 = create_sock_and_connect(fd_client1, PORT);
    ASSERT_EQ(cr1, 0) << "[first] create_sock_and_connect fault, code = " << cr1;
    UniqueFd fd_client2;
    Client c(std::move(fd_client2));
    cr1 = create_sock_and_connect(c.fd_, PORT);
    ASSERT_EQ(cr1, 0) << "[Second] create_sock_and_connect fault, code = " << cr1;

    std::string name1 = pack("Dmitriy");
    std::string name2 = pack("Vanya");

    int re = received_message(fd_client1.get());
    ASSERT_EQ(re, 0) << "[first] received_message fault, code = " << re;
    re = received_message(c.fd_.get());
    ASSERT_EQ(re, 0) << "[second] received_message fault, code = " << re;

    bool yes = send_message(fd_client1.get(), name1.data(), name1.size());
    ASSERT_TRUE(yes) << "[first] send_message(name) fault";
    yes = send_message(c.fd_.get(), name2.data(), name2.size());
    ASSERT_TRUE(yes) << "[second] send_message(name) fault";

    re = received_message(fd_client1.get());
    ASSERT_EQ(re, 0) << "[first] received_message fault, code = " << re;

    re = received_message(fd_client1.get());
    ASSERT_EQ(re, 0) << "[first] received_message fault, code = " << re;

    re = received_message(c.fd_.get());
    ASSERT_EQ(re, 0) << "[first] received_message fault, code = " << re;

    std::string command = pack("/create cs2room");
    yes = send_message(fd_client1.get(), command.data(), command.size());
    ASSERT_TRUE(yes) << "[first] send_message(command) fault";
    re = received_message(fd_client1.get());
    ASSERT_EQ(re, 0) << "[first] received_message fault, code = " << re;

    command = pack("/join cs2room");
    yes = send_message(c.fd_.get(), command.data(), command.size());
    ASSERT_TRUE(yes) << "[second] send_message(command) fault";
    re = received_message(c.fd_.get());
    ASSERT_EQ(re, 0) << "[first] received_message fault, code = " << re;
    Client *client_server = srv_->helper_for_tests_find_client("Vanya");
    ASSERT_NE(client_server, nullptr) << "Client not found";
    int val = srv_->helper_for_tests_find_in_room("cs2room", client_server);
    ASSERT_EQ(val, 0) << "Google test create cs2room failed, code = " << val;
}

TEST_F(RoomServerTest, ClientDeleteRoom)
{
    UniqueFd client_fd;
    int cr1 = create_sock_and_connect(client_fd, PORT);
    ASSERT_EQ(cr1, 0) << "[first] Error create_sock_and_connect, code = " << cr1;

    int re = received_message(client_fd.get());
    ASSERT_EQ(re, 0) << "[first] Error received_message, code = " << re;

    std::string name = pack("disgracceee");

    bool se = send_message(client_fd.get(), name.data(), name.size());
    ASSERT_TRUE(se) << "[first] Error send_message";

    re = received_message(client_fd.get());
    ASSERT_EQ(re, 0) << "[first] Error received_message, code = " << re;

    std::string command = pack("/create team");
    se = send_message(client_fd.get(), command.data(), command.size());
    ASSERT_TRUE(se) << "[first] Error send_message(command)";
    re = received_message(client_fd.get());
    ASSERT_EQ(re, 0) << "[first] Error received_message(command), code = " << re;
    std::string room{};
    command.clear();
    command = pack("/room");
    se = send_message(client_fd.get(), command.data(), command.size());
    ASSERT_TRUE(se) << "[first] Error send_message(command)";
    re = received_message(client_fd.get(), &room);
    ASSERT_EQ(re, 0) << "[first] Error received_message(command), code = " << re;
    ASSERT_EQ(room, "You are from: \"team\" room") << "[first] /room fault";
    command.clear();
    command = pack("/delete team");
    se = send_message(client_fd.get(), command.data(), command.size());
    ASSERT_TRUE(se) << "[first] Error send_message(command)";
    re = received_message(client_fd.get());
    ASSERT_EQ(re, 0) << "[first] Error received_message(command), code = " << re;
    command.clear();
    command = pack("/room");
    se = send_message(client_fd.get(), command.data(), command.size());
    ASSERT_TRUE(se) << "[first] Error send_message(command)";
    re = received_message(client_fd.get(), &room);
    ASSERT_EQ(re, 0) << "[first] Error received_message(command), code = " << re;
    ASSERT_EQ(room, "You are from: \"general\" room") << "[first] /delete fault";
}

TEST_F(RoomServerTest, CreatorDisconnectDeletesRoomAndMovesMembers)
{
    UniqueFd fd_client1;
    UniqueFd fd_client2;
    int cr1 = create_sock_and_connect(fd_client1, PORT);
    ASSERT_EQ(cr1, 0) << "[first] create_sock_and_connect fault, code = " << cr1;
    int cr2 = create_sock_and_connect(fd_client2, PORT);
    ASSERT_EQ(cr2, 0) << "[second] create_sock_and_connect fault, code = " << cr2;

    int re = received_message(fd_client1.get());
    ASSERT_EQ(re, 0) << "[first] greeting fault";
    re = received_message(fd_client2.get());
    ASSERT_EQ(re, 0) << "[second] greeting fault";

    std::string name1 = pack("dmitriy");
    std::string name2 = pack("vasiliy");
    ASSERT_TRUE(send_message(fd_client1.get(), name1.data(), name1.size()));
    ASSERT_TRUE(send_message(fd_client2.get(), name2.data(), name2.size()));

    // каждый получает Welcome; "connected" уходит только другим
    re = received_message(fd_client1.get());
    ASSERT_EQ(re, 0); // Welcome
    re = received_message(fd_client2.get());
    ASSERT_EQ(re, 0); // Welcome
    re = received_message(fd_client1.get());
    ASSERT_EQ(re, 0); // "connected" от регистрации vasiliy — только client1

    std::string command = pack("/create team");
    ASSERT_TRUE(send_message(fd_client1.get(), command.data(), command.size()));
    re = received_message(fd_client1.get());
    ASSERT_EQ(re, 0);

    command = pack("/join team");
    ASSERT_TRUE(send_message(fd_client2.get(), command.data(), command.size()));
    re = received_message(fd_client2.get());
    ASSERT_EQ(re, 0);

    // проверяем, что оба в team
    Client *member = srv_->helper_for_tests_find_client("vasiliy");
    ASSERT_NE(member, nullptr);
    ASSERT_EQ(srv_->helper_for_tests_find_in_room("team", member), 0);

    // создатель уходит: half-close, сервер увидит recv == 0
    ASSERT_EQ(shutdown(fd_client1.get(), SHUT_RDWR), 0);

    // даём серверу цикл epoll на обработку disconnect
    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    ASSERT_EQ(srv_->helper_for_tests_find_room("team"), 0)
        << "room must be deleted after creator disconnect";
    ASSERT_EQ(srv_->helper_for_tests_find_in_room("general", member), 0)
        << "member must be moved to general";
}