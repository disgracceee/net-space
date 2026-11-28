#include <netchat/server.hpp>



int main(){
    netchat::server serv(8080);
    serv.run();
    return 0;
}