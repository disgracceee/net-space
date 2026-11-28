#pragma once
#include <sys/epoll.h>
#include <netchat/unique_fd.hpp>
#include <cstdint>

namespace netchat
{

    class Epoll
    {
    public:
    explicit Epoll();
    [[nodiscard]] bool try_del(int fd) noexcept;
    [[nodiscard]] bool try_add(void * ptr, int fd, uint32_t mask) noexcept;
    [[nodiscard]] bool try_mod(void* ptr, int fd, uint32_t mask) noexcept;
    [[nodiscard]]int wait(epoll_event * ptr, int timeout, int max_events);
    int get() const noexcept;

    private:
        UniqueFd fd_;
    };
}
