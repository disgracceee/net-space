#include <netchat/length-prefixed-protocol.hpp>
#include <arpa/inet.h>
#include <cstring>
#include <netchat/config.hpp>

namespace netchat
{

    void packaging_prefix_proto(const char *data, std::string &out, uint32_t len)
    {
        uint32_t len_ = htonl(len);
        const char *p = reinterpret_cast<const char *>(&len_);
        out.append(p, header);
        out.append(data, len);
    }

    bool parse_message(std::string &inbuff, std::vector<std::string> &out)
    {
        std::size_t offset = 0;

        while (true)
        {
            std::size_t available = inbuff.size() - offset;

            if (available < header)
            {
                break;
            }

            uint32_t len_be = 0;
            memcpy(&len_be, inbuff.data() + offset, header);
            uint32_t len = ntohl(len_be);

            if (len > MAX_PAYLOAD)
            {
                return false;
            }
            if (available - header < len)
            {
                break;
            }
            std::string data(inbuff.data() + offset + header, len);
            out.push_back(data);
            offset += len + header;
        }

        if (offset)
        {
            inbuff.erase(0, offset);
        }
        return true;
    }

    bool parse_message(std::string &inbuff, std::string &out)
    {
        std::size_t offset = 0;
        int ntok = 0;
        while (true)
        {
            if(ntok != 0){
                break;
            }
            std::size_t available = inbuff.size() - offset;

            if (available < header)
            {
                break;
            }

            uint32_t len_be = 0;
            memcpy(&len_be, inbuff.data() + offset, header);
            uint32_t len = ntohl(len_be);

            if (len > MAX_PAYLOAD)
            {
                return false;
            }
            if (available - header < len)
            {
                break;
            }

            if(ntok == 0){
                out.assign(inbuff.data() + offset + header, len);
                ++ntok;
            }
            offset += len + header;
        }
        if(offset){
            inbuff.erase(0, offset);
        }

        return true;
    }
}