#pragma once
#include <cstring>
#include <cstdint>



namespace netchat {
constexpr std::size_t MAX_OUTBUFF = 4 + (1024 * 1024) + (1024 * 8);
constexpr std::size_t MAX_INBUFF = 4 + (1024 * 1024) + (1024 * 8);
constexpr std::size_t MAX_PAYLOAD = 1024 * 1024;
constexpr std::size_t header = sizeof(uint32_t);
constexpr int MAX_EVENTS = 64;
}