#pragma once
#include <netchat/unique_fd.hpp>
#include <string>
#include <cstdint>


namespace netchat
{
    struct Client
    {
        explicit Client(int fd) : fd_(fd) {}
        explicit Client(UniqueFd && fd) : fd_(std::move(fd)) {}
        UniqueFd fd_;
        std::string inbuff{};
        std::string outbuff{};
        bool alive = true;
        bool fin = false;
        uint32_t event = 0;
        std::string name;
        bool name_enter = false;
        bool send_enter_name = false;
        std::string nameroom = "general";
    };

}