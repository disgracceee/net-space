#include "netchat/room.hpp"


namespace netchat {
    void Room::join(Client *c){
        (*this).clients_.insert(c);
    }
    void Room::leave(Client *c)
    {
        (*this).clients_.erase(c);
    }
}