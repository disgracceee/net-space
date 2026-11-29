#include <unordered_set>
#include <unordered_map>
#include <string>
#include <client.hpp>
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
        [[nodiscard]] bool join(Client *c);
        [[nodiscard]] bool leave(Client * c);

        Client * creator() const { return creator_;}
        std::size_t users() const { return clients_.size(); }
        const std::string& name() const { return name_; }
    };

}