#include <sys/socket.h>
#include <netchat/server.hpp>
#include <cstdint>
#include <sys/epoll.h>
#include <string_view>
#include <system_error>
#include <signal.h>

namespace netchat
{
    server::server(uint16_t port) : fd_lst(create_listener_socket(port)) {}
    void server::run()
    {
        signal(SIGPIPE, SIG_IGN);
        add_lst_in_epoll(EPOLLET | EPOLLIN, fd_lst.get());
        while (true)
        {
            int n = epoll_fd.wait(events, -1, MAX_EVENTS);

            if (n == 0)
            {
                continue;
            }
            if (n < 0)
            {
                if (errno == EAGAIN)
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
                    if (c->name_enter)
                    {
                        recv(c);
                    }
                    else
                    {
                        first_msg_for_name(c);
                        if (c->alive == false)
                        {
                            dead_clients.push_back(c);
                            continue;
                        }
                    }
                }
                if(!c->alive){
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
                clients.erase((*it)->fd_.get());
                ++it;
            }
            dead_clients.clear();
            continue;
        }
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
            std::string messages{};
            if (n > 0)
            {
                if (c->inbuff.size() + n > MAX_INBUFF)
                {
                    c->alive = false;
                    break;
                }
                c->inbuff.append(buff, n);
                if (!parse_message(c->inbuff, messages, c->name))
                {
                    c->alive = false;
                    break;
                }
                broadcast(c, messages);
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
        for (auto &[fd, cl] : clients)
        {
            if (!cl.get()->alive || cl.get() == from)
            {
                continue;
            }
            if (cl.get()->outbuff.size() + msg.size() > MAX_OUTBUFF)
            {
                cl.get()->alive = false;
                continue;
            }

            cl.get()->outbuff.append(msg.data(), msg.size());

            if (!update_event(cl.get()))
            {
                cl.get()->alive = false;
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
    void server::first_msg_for_name(Client *c)
    {
        char buff[1024];
        while (true)
        {
            ssize_t n = ::recv(c->fd_.get(), buff, sizeof(buff), 0);
            if (n > 0)
            {
                if (c->inbuff.append(buff, n).size() > MAX_INBUFF)
                {
                    c->alive = false;
                    return;
                }
                std::string name{};
                if (!parse_message(c->inbuff, name))
                {
                    c->alive = false;
                    return;
                }
                if (name.empty())
                {
                    continue;
                }

                if (name.size() > 20 || name.size() < 6)
                {
                    std::string msg = (name.size() > 20)
                                          ? "Your name cannot be longer than 20 characters. Enter new name:"
                                          : "Your name cannot be small than 6 characters. Enter new name:";
                    packaging_prefix_proto(msg.data(), c->outbuff, static_cast<uint32_t>(msg.size()));
                    send(c);
                    if (!c->alive)
                    {
                        return;
                    }
                    continue;
                }
                c->name = name;
                c->name_enter = true;
                return;
            }
            else if (n == 0)
            {
                c->fin = true;
                break;
            }
            else if (n < 0)
            {
                if (errno == ECONNRESET || errno == ECONNABORTED || errno == EPIPE)
                {
                    c->alive = false;
                    return;
                }
                else if (errno == EAGAIN || errno == EWOULDBLOCK)
                {
                    return;
                }
                else if (errno == EINTR)
                {
                    continue;
                }
                c->alive = false;
                perror("fatal error recv(name)");
                return;
            }
        }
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
        clients.erase(c->fd_.get());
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
}