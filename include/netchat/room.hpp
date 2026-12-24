#pragma once
#include <unordered_set>
#include <string>
#include <netchat/client.hpp>
namespace netchat
{
    class Room
    {
    private:
        std::string name_{};
        Client *creator_ = nullptr;
        std::unordered_set<Client *> clients_;

    public:
        explicit Room(std::string nameroom, Client *c = nullptr) : name_(std::move(nameroom)), creator_(c) {}
        void join(Client *c);
        void leave(Client * c);
        void clear() { clients_.clear(); } 

        Client * creator() const { return creator_;}
        std::size_t users() const { return clients_.size(); }
        const std::string& name() const { return name_; }
        const std::unordered_set<Client*>& clients() const { return clients_; }
    };

}