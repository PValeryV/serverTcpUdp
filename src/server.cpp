#define MAX_BUF_SIZE 4096
#include "server.h"

#include <cstring>
#include <iostream>
#include <sys/epoll.h>
#include <fcntl.h>
#include <errno.h>
#include <chrono>
#include <iomanip>
#include <sstream>


#include <chrono>
#include <sstream>
#include <iomanip>

std::string WebServer::answerMessage(const std::string& msg){
    using namespace std::chrono;

    std::string reply;

    if (msg == "/time") {
        auto now = system_clock::now();
        std::time_t t = system_clock::to_time_t(now);
        std::tm* tm = std::localtime(&t);

        std::ostringstream oss;
        oss << std::put_time(tm, "%Y-%m-%d %H:%M:%S");
        reply = oss.str() + "\n";

    } else if (msg == "/stats") {
        reply = "Total clients = " + std::to_string(totalClients) +
                " now connected = " + std::to_string(client_.size()) + "\n";

    } else if (msg == "/shutdown") {
        reply = "Server shutdown\n";
        stop(); // isRunning = false

    } else {
        reply =  msg + "\n";
    }

    return reply;
}

int makeNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) return -1;
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) return -1;
    return 0;
}

bool Socket(int *tcp_fd, int *udp_fd){
    *tcp_fd = socket(AF_INET,SOCK_STREAM,0);
     if (*tcp_fd < 0) {
    	 perror("socket"); 
        return false;
	}
	*udp_fd=socket(AF_INET,SOCK_DGRAM,0);
    if(*udp_fd<0){
        perror("Socket UDP");
        return false;
    }
    return true;
}

bool Bind(int socktcpfd,int sockudpfd,const struct sockaddr *addr, socklen_t addrlen){
     if(bind(socktcpfd,addr,addrlen)< 0){
        perror("bind TCP");
        return false;
     }
     if(bind(sockudpfd,addr,addrlen)<0){
         perror("Bind Udp");
         return false;
     }
     return true;

}
bool WebServer::Listen(int tcp_fd,int n){
     if(listen(tcp_fd,n)< 0){
        perror("listen TCP");
        return false;
     }
     std::cout<< "Сервера запущены, порт:" << port_<<"\n";
     return true;
}


int WebServer::start()
{
    int serverTcp_fd = -1;
    int serverUdp_fd = -1;

    // создаю сокеты
    if (!Socket(&serverTcp_fd, &serverUdp_fd))
        return -1;

    // адрес
    sockaddr_in server_adr{};
    server_adr.sin_family = AF_INET;
    inet_pton(AF_INET, host_.c_str(), &server_adr.sin_addr);
    server_adr.sin_port = htons(port_);

    int opt = 1;
    setsockopt(serverTcp_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    setsockopt(serverUdp_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // привязка
    if (!Bind(serverTcp_fd, serverUdp_fd,
              reinterpret_cast<sockaddr*>(&server_adr),
              sizeof(server_adr))) {
        return -1;
    }

    // слушаю
    if (!Listen(serverTcp_fd, 1000))  return -1;


    if (makeNonBlocking(serverTcp_fd) < 0) return -1;
    if (makeNonBlocking(serverUdp_fd) < 0) return -1;

    // создаю epoll
    int epoll_fd = epoll_create1(0);
    if (epoll_fd < 0) {
        perror("epoll_create1");
        return -1;
    }

    epoll_event ev{};
    epoll_event events[64];

    
    ev.events = EPOLLIN;
    ev.data.fd = serverTcp_fd;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, serverTcp_fd, &ev) < 0) {
        perror("epoll_ctl serverTcp_fd");
        return -1;
    }

    ev.events = EPOLLIN;
    ev.data.fd = serverUdp_fd;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, serverUdp_fd, &ev) < 0) {
        perror("epoll_ctl serverUdp_fd");
        return -1;
    }

    isRunning = true;
    std::cout << "TCP+UDP сервер запущен, порт: " << port_ << "\n";

    while (isRunning) {
        int n = epoll_wait(epoll_fd, events, 64, -1);
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("epoll_wait");
            break;
        }

        for (int i = 0; i < n; ++i) {
            int fd = events[i].data.fd;
            uint32_t evmask = events[i].events;

            if (evmask & (EPOLLERR | EPOLLHUP)) {
                if (fd == serverTcp_fd || fd == serverUdp_fd) {
                    isRunning = false;
                } else {
                    close(fd);
                    client_.erase(fd);
                    epoll_ctl(epoll_fd, EPOLL_CTL_DEL, fd, nullptr);
                }
                continue;
            }

            if (fd == serverTcp_fd) {
                while (true) {
                    sockaddr_in client_addr{};
                    socklen_t client_len = sizeof(client_addr);
                    int client_fd = accept(serverTcp_fd,
                                           reinterpret_cast<sockaddr*>(&client_addr),
                                           &client_len);
                    if (client_fd < 0) {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            break;
                        }
                        perror("accept");
                        break;
                    }

                    makeNonBlocking(client_fd);

                    Client c;
                    c.is_connected = true;
                    c.timeConnect  = std::time(nullptr);
                    c.adres         = client_addr;
                    c.buf.clear();
                    client_.insert({client_fd, c});
                    ++totalClients;

                    epoll_event cev{};
                    cev.events = EPOLLIN;
                    cev.data.fd = client_fd;
                    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &cev) < 0) {
                        perror("epoll_ctl client_fd");
                        close(client_fd);
                        client_.erase(client_fd);
                    }

                    std::cout << "Новый TCP клиент: fd=" << client_fd << "\n";
                }

            } else if (fd == serverUdp_fd) {
                char buf[MAX_BUF_SIZE];
                sockaddr_in cli{};
                socklen_t cli_len = sizeof(cli);

                ssize_t len = recvfrom(serverUdp_fd, buf, sizeof(buf), 0,
                                       reinterpret_cast<sockaddr*>(&cli),
                                       &cli_len);
                if (len <= 0)
                    continue;

                std::string msg(buf, buf + len);
                while (!msg.empty() && (msg.back() == '\n' || msg.back() == '\r'))
                    msg.pop_back();

                std::string reply;
                reply = answerMessage(msg);
                sendto(serverUdp_fd, reply.data(), reply.size(), 0, reinterpret_cast<sockaddr*>(&cli), cli_len);
            } else {
                char tempBuf[MAX_BUF_SIZE];
                while (true) {
                    ssize_t len = recv(fd, tempBuf, sizeof(tempBuf), 0);
                    if (len < 0) {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            break; 
                        }
                        perror("recv");
                        close(fd);
                        client_.erase(fd);
                        epoll_ctl(epoll_fd, EPOLL_CTL_DEL, fd, nullptr);
                        break;
                    } else if (len == 0) {
                        close(fd);
                        client_.erase(fd);
                        epoll_ctl(epoll_fd, EPOLL_CTL_DEL, fd, nullptr);
                        break;
                    } else {
                        auto it = client_.find(fd);
                        if (it == client_.end()) {
                            close(fd);
                            epoll_ctl(epoll_fd, EPOLL_CTL_DEL, fd, nullptr);
                            break;
                        }
                        Client& client = it->second;
                        client.buf.append(tempBuf, len);

                        if (client.buf.size() > MAX_BUF_SIZE) {
                            close(fd);
                            client_.erase(fd);
                            epoll_ctl(epoll_fd, EPOLL_CTL_DEL, fd, nullptr);
                            break;
                        }

                        handlerClientBufTCP(fd);
                    }
                }
            }
        }
    }

    if (serverTcp_fd != -1) {
        close(serverTcp_fd);
        serverTcp_fd = -1;
    }
    if (serverUdp_fd != -1) {
        close(serverUdp_fd);
        serverUdp_fd = -1;
    }

    for (auto &pair : client_) {
        close(pair.first);
    }
    client_.clear();
    totalClients = 0;

    close(epoll_fd);

    return 0;
}

void WebServer::stop(){
	isRunning = false;
}


void WebServer::handlerClientBufTCP(int fd)
{
    auto it = client_.find(fd);
    if (it == client_.end())
        return;

    std::string& buf = it->second.buf;

    while (true) {
        std::size_t position = buf.find('\n');
        if (position == std::string::npos) {
            break;
        }
        std::string temp = buf.substr(0, position);
        buf.erase(0, position + 1);
        if (!temp.empty() && temp.back() == '\r') {
            temp.pop_back();
        }
        temp = answerMessage(temp);
            send(fd, temp.data(), temp.size(), MSG_NOSIGNAL);
        
    }
}

