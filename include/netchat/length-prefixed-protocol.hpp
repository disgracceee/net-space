#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace netchat {
    void packaging_prefix_proto(const char *data, std::string &out, uint32_t len);
    bool parse_message(std::string &inbuff, std::string &out, std::string_view name);
    bool parse_message(std::string &inbuff, std::string &out);
}