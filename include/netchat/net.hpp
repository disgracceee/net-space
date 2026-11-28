#pragma once
#include <netchat/unique_fd.hpp>
#include <cstdint>

namespace netchat
{
    UniqueFd create_listener_socket(std::uint16_t port);
    [[nodiscard]] bool set_nonblocking(int fd);
    void set_reuse(int fd);
}