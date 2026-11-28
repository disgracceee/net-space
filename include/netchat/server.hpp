#pragma once
#include <netchat/length-prefixed-protocol.hpp>
#include <netchat/unique_fd.hpp>
#include <netchat/net.hpp>
#include <netchat/epoll.hpp>
#include <netchat/client.hpp>
#include <netchat/config.hpp>
#include <unordered_map>
#include <memory>
namespace netchat
{
    class server
    {
    public:
        explicit server(uint16_t port);
        void run();
    private:
        void recv(Client *c);
        void accept();
        void send(Client *c);
        void disconnect(Client *c);
        void broadcast(const Client *from, std::string_view msg);
        bool update_event(Client * c);
        bool add_lst_in_epoll(uint32_t mask, int fd);
        void first_msg_for_name(Client * c);
        bool first_msg_for_cl(Client *c);

        UniqueFd fd_lst;
        Epoll epoll_fd;
        std::unordered_map<int, std::unique_ptr<Client>> clients;
        epoll_event events[MAX_EVENTS];
        std::vector<Client*> dead_clients{};
    };
}