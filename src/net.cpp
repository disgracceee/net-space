#include <netchat/net.hpp>

#include <sys/socket.h>   
#include <netinet/in.h>   
#include <arpa/inet.h>    
#include <fcntl.h>        
#include <cerrno>         
#include <system_error>   

namespace netchat
{
    namespace
    {
        [[noreturn]] void throw_errno(const char *what)
        {
            throw std::system_error(errno, std::system_category(), what);

        }
    }
    UniqueFd create_listener_socket(std::uint16_t port)
    {
        UniqueFd fd_lst(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
        if (fd_lst.get() < 0)
        {
            throw_errno("socket(fd_lst)");
        }

        set_reuse(fd_lst.get());
        if(!set_nonblocking(fd_lst.get())){
            throw std::system_error(errno, std::system_category(), "set_noblocking");
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_port = htons(port);

        if (bind(fd_lst.get(), reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0)
        {
            throw_errno("bind");
        }

        if (listen(fd_lst.get(), SOMAXCONN) < 0)
        {
            throw_errno("listen");
        }

        return fd_lst;
    }
    bool set_nonblocking(int fd)
    {
        int flags = fcntl(fd, F_GETFL, 0);
        if (flags < 0)
        {
            perror("set_noblocking(fcntl(F_GETFL))");
            return false;
        }
        if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
        {
            perror("set_noblocking(fcntl(F_SETFL))");
            return false;
        }
        return true;
    }
    void set_reuse(int fd)
    {
        int reuse = 1;
        if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0)
        {
            throw_errno("setsockopt(SO_REUSEADDR)");
        }
    }
}
