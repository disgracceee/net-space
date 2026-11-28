#include <netchat/epoll.hpp>
#include <system_error>
#include <cerrno>

namespace netchat
{
    Epoll::Epoll()  : fd_(epoll_create1(EPOLL_CLOEXEC))
    {
        if (!fd_)
        {
            throw std::system_error(errno, std::system_category(), "fatal: epoll_create");
        }
    }
    bool Epoll::try_del(int fd) noexcept
    {
        if (epoll_ctl((*this).get(), EPOLL_CTL_DEL, fd, nullptr) < 0)
        {
            return false;
        }
        return true;
    }
    bool Epoll::try_add(void *ptr, int fd, uint32_t mask) noexcept
    {
        epoll_event ev{};
        ev.data.ptr = ptr;
        ev.events = mask;
        if (epoll_ctl((*this).get(), EPOLL_CTL_ADD, fd, &ev) < 0)
        {
            return false;
        }
        return true;
    }
    bool Epoll::try_mod(void *ptr, int fd, uint32_t mask) noexcept
    {
        epoll_event ev{};
        ev.data.ptr = ptr;
        ev.events = mask;

        if (epoll_ctl((*this).get(), EPOLL_CTL_MOD, fd, &ev) < 0)
        {
            return false;
        }
        
        return true;
    }
    int Epoll::wait(epoll_event *ptr, int timeout, int max_events)
    {
        int n = epoll_wait((*this).get(), ptr, max_events, timeout);
        if(n < 0){
            if(errno == EINTR){
                return 0;
            }
            throw std::system_error(errno, std::system_category(), "fatal: epoll_wait");
        }
        return n; 

    }
    int Epoll::get() const noexcept
    {
        return (*this).fd_.get();
    }
}