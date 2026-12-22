#pragma once
#include <netchat/length-prefixed-protocol.hpp>
#include <netchat/unique_fd.hpp>
#include <netchat/net.hpp>
#include <netchat/epoll.hpp>
#include <netchat/client.hpp>
#include <netchat/config.hpp>
#include <netchat/room.hpp>
#include <unordered_map>
#include <memory>
#include <atomic>
#include <mutex>
namespace netchat
{
    class server
    {
    public:
        explicit server(uint16_t port);
        void run();
        int helper_for_tests_find_room(const std::string& nameroom);
        int helper_for_tests_find_in_room(const std::string& nameroom, Client * c);
        Client* helper_for_tests_find_client(const std::string& name);
        void stop() { running.store(false); }
    private:
        void recv(Client *c);
        void accept();
        void send(Client *c);
        void disconnect(Client *c);
        void broadcast(const Client *from, std::string_view msg);
        bool update_event(Client *c);
        bool add_lst_in_epoll(uint32_t mask, int fd);
        bool first_msg_for_cl(Client *c);
        void parse_msg_on_toks_for_command(Client *c, std::string_view msg);
        void message_command(Client *c, std::string_view *toks, std::size_t ntoks);
        void helper_for_message_if_error(std::string error, Client *c);
        void move_all_to_general(Room & r, Client * c);

        UniqueFd fd_lst;
        Epoll epoll_fd;
        std::unordered_map<int, std::unique_ptr<Client>> clients;
        std::unordered_set<std::string> name_users;
        epoll_event events[MAX_EVENTS];
        std::vector<Client *> dead_clients{};
        std::unordered_map<std::string, Room> rooms;
        std::atomic<bool> running = true;
        mutable std::mutex state_mutex;
    };
}