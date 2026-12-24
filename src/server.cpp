#include <sys/socket.h>
#include <netchat/server.hpp>
#include <cstdint>
#include <sys/epoll.h>
#include <string_view>
#include <system_error>
#include <signal.h>

namespace netchat
{
    void server::helper_for_message_if_error(std::string error, Client *c)
    {
        if (c->outbuff.size() + error.size() > MAX_OUTBUFF)
        {
            c->alive = false;
            return;
        }
        packaging_prefix_proto(error.data(), c->outbuff, static_cast<uint32_t>(error.size()));
        send(c);
    }
    void server::move_all_to_general(Room &r, Client *c)
    {
        auto members = r.clients();
        for (auto cl : members)
        {
            if (cl == c)
            {
                c->nameroom = "general";
                r.leave(c);
                rooms.at("general").join(c);
                continue;
            }
            if(!cl->alive){
                continue;
            }
            helper_for_message_if_error("You are moved to general because creator delete this room", cl);
            rooms.at("general").join(cl);
            cl->nameroom = "general";
        }
    }
    server::server(uint16_t port) : fd_lst(create_listener_socket(port))
    {
        rooms.try_emplace("general", "general");
    }
    void server::run()
    {
        signal(SIGPIPE, SIG_IGN);
        add_lst_in_epoll(EPOLLET | EPOLLIN, fd_lst.get());
        while (running.load())
        {
            int n = epoll_fd.wait(events, 100, MAX_EVENTS);
            std::lock_guard<std::mutex> mtx(state_mutex);
            if (n == 0)
            {
                continue;
            }
            if (n < 0)
            {
                if (errno == EINTR)
                {
                    continue;
                }
                throw std::system_error(errno, std::system_category(), "fatal epoll_wait");
            }
            for (int i = 0; i < n; i++)
            {
                Client *c = nullptr;
                if (events[i].data.ptr == nullptr)
                {
                    accept();
                    continue;
                }
                else if (events[i].data.ptr != nullptr)
                {
                    c = static_cast<Client *>(events[i].data.ptr);
                    recv(c);
                }
                if (!c->alive)
                {
                    dead_clients.push_back(c);
                    continue;
                }
                if ((c->alive && !c->outbuff.empty()) || (c->fin && !c->outbuff.empty()))
                {
                    send(c);
                }
                if ((!c->alive) || (c->fin && c->outbuff.empty()))
                {
                    c->alive = false;
                    dead_clients.push_back(c);
                }
            }

            for (auto it = dead_clients.begin(); it != dead_clients.end();)
            {
                broadcast(*it, "disconnected");
                disconnect(*it);
                ++it;
            }
            dead_clients.clear();
            continue;
        }
    }
    int server::helper_for_tests_find_room(const std::string &nameroom)
    {
        std::lock_guard<std::mutex> mtx(state_mutex);
        auto it = rooms.find(nameroom);
        if (it != rooms.end())
        {
            return 1;
        }
        else
        {
            return 0;
        }
    }
    int server::helper_for_tests_find_in_room(const std::string &nameroom, Client *c)
    {
        std::lock_guard<std::mutex> mtx(state_mutex);
        auto it = rooms.find(nameroom);
        if (it == rooms.end())
        {
            return -1;
        }
        auto it2 = (*it).second.clients().find(c);
        if (it2 == (*it).second.clients().end())
        {
            return -2;
        }
        return 0;
    }
    Client *server::helper_for_tests_find_client(const std::string &name)
    {
        std::lock_guard<std::mutex> mtx(state_mutex);
        for (auto &[fd, client] : clients)
        {
            if (client.get()->name == name)
            {
                return client.get();
            }
        }
        return nullptr;
    }
    void server::recv(Client *c)
    {
        char buff[4096];
        while (true)
        {
            if (!c->alive)
            {
                break;
            }
            ssize_t n = ::recv(c->fd_.get(), buff, sizeof(buff), 0);
            std::vector<std::string> messages{};
            if (n > 0)
            {
                if (c->inbuff.size() + n > MAX_INBUFF)
                {
                    c->alive = false;
                    break;
                }
                c->inbuff.append(buff, n);
                if (!parse_message(c->inbuff, messages))
                {
                    c->alive = false;
                    break;
                }
                for (std::string &str : messages)
                {
                    if (!c->name_enter && !str.empty())
                    {
                        if (str[0] == '/')
                        {
                            helper_for_message_if_error("first message cannot be command", c);
                            if (!c->alive)
                            {
                                break;
                            }
                            continue;
                        }
                        else if (str.size() > 20 || str.size() < 5)
                        {
                            helper_for_message_if_error(str.size() > 20
                                                            ? "Name cannot be longest 20 characters.\nEnter new name:"
                                                            : "Name cannot be small 5 characters.\nEnter new name:",
                                                        c);
                            if (!c->alive)
                            {
                                break;
                            }
                            continue;
                        }
                        if (name_users.find(str) != name_users.end())
                        {
                            helper_for_message_if_error("This name is used. Please use unique name\n", c);
                            if (!c->alive)
                            {
                                break;
                            }
                            continue;
                        }
                        name_users.emplace(str);
                        c->name.assign(str);
                        c->name_enter = true;
                        helper_for_message_if_error("Welcome to the server! Use /help to communicate with the server.", c);
                        if (!c->alive)
                        {
                            break;
                        }
                        broadcast(c, "connected\n");
                        continue;
                    }
                    if (!str.empty() && str[0] == '/')
                    {
                        parse_msg_on_toks_for_command(c, str);
                        if (!c->alive)
                        {
                            break;
                        }
                        continue;
                    }
                    else
                    {
                        broadcast(c, str);
                        continue;
                    }
                }
            }
            else if (n == 0)
            {
                c->fin = true;
                break;
            }
            else if (n < 0)
            {
                if (errno == EINTR)
                {
                    continue;
                }
                else if (errno == EWOULDBLOCK || errno == EAGAIN)
                {
                    break;
                }
                else
                {
                    c->alive = false;
                    perror("fatal error recv");
                    break;
                }
            }
        }
    }
    void server::accept()
    {

        while (true)
        {
            UniqueFd client = UniqueFd(::accept(fd_lst.get(), nullptr, nullptr));
            int fd_client = client.get();
            if (fd_client >= 0)
            {
                if (!set_nonblocking(fd_client))
                {
                    continue;
                }
                auto it = std::make_unique<Client>(std::move(client));
                it.get()->event = EPOLLIN | EPOLLET;
                clients[fd_client] = std::move(it);
                if (!epoll_fd.try_add(clients[fd_client].get(), fd_client, clients[fd_client].get()->event))
                {
                    clients.erase(fd_client);
                    continue;
                }
                if (!first_msg_for_cl(clients[fd_client].get()))
                {
                    clients.erase(fd_client);
                    continue;
                }
                clients[fd_client].get()->nameroom = "general";
                rooms.at("general").join(clients[fd_client].get());
            }
            else if (fd_client < 0)
            {
                if (errno == EINTR)
                {
                    continue;
                }
                else if (errno == ECONNRESET || errno == ECONNABORTED || errno == EPIPE)
                {
                    continue;
                }
                else if (errno == EWOULDBLOCK || errno == EAGAIN)
                {
                    break;
                }
                perror("fatal error accept");
                break;
            }
        }
    }

    void server::broadcast(const Client *from, std::string_view msg)
    {
        if (!from->name_enter)
        {
            return;
        }
        std::string msg_with_prefix_client = "[" + from->name + "]: " + std::string(msg);
        std::string packaging{};
        packaging_prefix_proto(msg_with_prefix_client.data(), packaging, msg_with_prefix_client.size());
        for (auto *cl : rooms.at(from->nameroom).clients())
        {
            if (!cl->alive || cl == from)
            {
                continue;
            }
            if (!cl->name_enter)
            {
                continue;
            }
            if (cl->outbuff.size() + packaging.size() > MAX_OUTBUFF)
            {
                cl->alive = false;
                continue;
            }

            cl->outbuff.append(packaging.data(), packaging.size());

            if (!update_event(cl))
            {
                cl->alive = false;
                continue;
            }
        }
    }

    bool server::update_event(Client *c)
    {
        uint32_t mask = EPOLLET;

        if (c->inbuff.size() < MAX_INBUFF)
        {
            mask |= EPOLLIN;
        }
        if (!c->outbuff.empty())
        {
            mask |= EPOLLOUT;
        }

        if (mask == c->event)
        {
            return true;
        }

        if (!epoll_fd.try_mod(c, c->fd_.get(), mask))
        {
            return false;
        }

        c->event = mask;
        return true;
    }
    bool server::add_lst_in_epoll(uint32_t mask, int fd)
    {
        if (!epoll_fd.try_add(nullptr, fd, mask))
        {
            return false;
        }
        return true;
    }
    void server::send(Client *c)
    {
        std::size_t sent = 0;
        while (sent < c->outbuff.size())
        {
            ssize_t n = ::send(c->fd_.get(), c->outbuff.data() + sent, c->outbuff.size() - sent, 0);
            if (n > 0)
            {
                sent += static_cast<std::size_t>(n);
                continue;
            }
            else if (n == 0)
            {
                break;
            }
            else if (n < 0)
            {
                if (errno == EINTR)
                {
                    continue;
                }
                else if (errno == ECONNABORTED || errno == ECONNRESET || errno == EPIPE)
                {
                    c->alive = false;
                    perror("send");
                    break;
                }
                else if (errno == EAGAIN || errno == EWOULDBLOCK)
                {
                    break;
                }
                else
                {
                    perror("fatal error send");
                    c->alive = false;
                    break;
                }
            }
        }
        c->outbuff.erase(0, sent);
        if (!update_event(c))
        {
            c->alive = false;
        }
    }
    void server::disconnect(Client *c)
    {
        if (c->name_enter)
        {
            name_users.erase(c->name);
        }
        std::vector<std::string> name_dell_room_if_creator{};
        for (auto &[name, room] : rooms)
        {
            if (room.creator() == nullptr)
            {
                continue;
            }
            if (room.creator() == c)
            {
                name_dell_room_if_creator.push_back(name);
            }
        }
        std::size_t i = 0;
        if (name_dell_room_if_creator.size() != 0)
        {
            while (i < name_dell_room_if_creator.size())
            {
                move_all_to_general(rooms.at(name_dell_room_if_creator[i]), c);
                rooms.erase(name_dell_room_if_creator[i]);
                i++;
            }
        }
        auto it = rooms.find(c->nameroom);
        if (it != rooms.end())
        {
            (*it).second.leave(c);
            clients.erase(c->fd_.get());
            return;
        }
        else
        {
            clients.erase(c->fd_.get());
            return;
        }
    }

    bool server::first_msg_for_cl(Client *c)
    {
        std::string msg_for_cl = "Enter your name: ";
        if (!c->send_enter_name)
        {
            packaging_prefix_proto(msg_for_cl.data(), c->outbuff, static_cast<uint32_t>(msg_for_cl.size()));
            send(c);
            if (c->alive == false)
            {
                return false;
            }
            c->send_enter_name = true;
            return true;
        }
        return true;
    }
    void server::parse_msg_on_toks_for_command(Client *c, std::string_view msg)
    {
        std::string_view tok[2];
        std::size_t ntok = 0;
        std::size_t i = 0;
        while (i < msg.size() && ntok < 2)
        {

            while (i < msg.size() && msg[i] == ' ')
            {
                i++;
                continue;
            }
            std::size_t start = i;
            while (i < msg.size() && msg[i] != ' ')
            {
                i++;
                continue;
            }

            tok[ntok++] = msg.substr(start, i - start);
            continue;
        }

        message_command(c, tok, ntok);
    }
    void server::message_command(Client *c, std::string_view *toks, std::size_t ntoks)
    {
        if (toks[0] == "/create")
        {
            if (ntoks < 2)
            {
                helper_for_message_if_error("You haven’t entered the room name.", c);
                return;
            }
            std::string tok1(toks[1]);

            if (toks[1] == "general")
            {
                helper_for_message_if_error("The room name cannot be general.", c);
                return;
            }
            else if (toks[1].size() > 14)
            {
                helper_for_message_if_error("Name room cannot be longest 14 characters", c);
                return;
            }
            else if (rooms.find(tok1) != rooms.end())
            {
                helper_for_message_if_error("The room name must not match any already existing rooms.", c);
                return;
            }
            else
            {
                rooms.try_emplace(tok1, tok1, c);
                Room &new_room = rooms.at(tok1);
                rooms.at(c->nameroom).leave(c);
                new_room.join(c);
                c->nameroom = tok1;
                helper_for_message_if_error("You create room: " + tok1, c);
                return;
            }
        }
        else if (toks[0] == "/join")
        {
            if (ntoks < 2)
            {
                helper_for_message_if_error("You haven’t entered the room name.", c);
                return;
            }
            std::string tok1(toks[1]);
            if (c->nameroom == tok1)
            {
                helper_for_message_if_error("You are already a member of the " + tok1 + " room", c);
                return;
            }
            auto it = rooms.find(tok1);
            if (it == rooms.end())
            {
                helper_for_message_if_error("Room name not found.", c);
                return;
            }
            else
            {
                rooms.at(c->nameroom).leave(c);
                (*it).second.join(c);
                c->nameroom = tok1;
                helper_for_message_if_error("You successfully joined to \"" + tok1 + "\" room", c);
                return;
            }
        }
        else if (toks[0] == "/leave")
        {
            if (ntoks != 1)
            {
                helper_for_message_if_error("You have entered extra characters. Please enter /leave.", c);
                return;
            }
            if (c->nameroom == "general")
            {
                helper_for_message_if_error("You cannot leave from general room", c);
                return;
            }
            else
            {
                std::string beforeroom = c->nameroom;
                rooms.at(c->nameroom).leave(c);
                rooms.at("general").join(c);
                c->nameroom = "general";

                helper_for_message_if_error("You left the " + beforeroom + " room and were redirected to the “general” room.", c);
                return;
            }
        }
        else if (toks[0] == "/delete")
        {
            if (ntoks < 2)
            {
                helper_for_message_if_error("You haven’t entered the room name.", c);
                return;
            }
            std::string tok1(toks[1]);
            auto it = rooms.find(tok1);
            if (it == rooms.end())
            {
                helper_for_message_if_error("Room name not found", c);
                return;
            }
            if ((*it).second.creator() == c)
            {
                move_all_to_general((*it).second, c);
                helper_for_message_if_error("You successfully delete room: \"" + tok1 + "\". And realocate to \"general\" room ", c);
                rooms.erase(tok1);
                return;
            }
            else
            {
                helper_for_message_if_error("You are not creator in this room and you don't have no authority to delete this room", c);
                return;
            }
        }
        else if (toks[0] == "/users")
        {
            if (ntoks != 1)
            {
                helper_for_message_if_error("You have entered extra characters. Please enter /users", c);
                return;
            }
            auto it = rooms.find(c->nameroom);
            if (it == rooms.end())
            {
                helper_for_message_if_error("You have entered extra characters. Please enter /users", c);
                return;
            }
            helper_for_message_if_error(std::to_string((*it).second.users()), c);
            return;
        }
        else if (toks[0] == "/room")
        {
            if (ntoks != 1)
            {
                helper_for_message_if_error("You have entered extra characters. Please enter /room", c);
                return;
            }
            auto it = rooms.find(c->nameroom);
            if (it == rooms.end())
            {
                helper_for_message_if_error("Not found room", c);
                return;
            }
            helper_for_message_if_error("You are from: \"" + c->nameroom + "\" room", c);
            return;
        }
        else if (toks[0] == "/help")
        {
            if (ntoks != 1)
            {
                helper_for_message_if_error("You have entered extra characters. Please enter /room", c);
                return;
            }
            helper_for_message_if_error("COMMANDS: \n /help \n /room \n /users \n /delete \n /leave \n /join \n /create", c);
            return;
        }
        else
        {
            helper_for_message_if_error("Unkown command.", c);
            return;
        }
    }
}