#pragma once
#include <string>
#include <unordered_map>
#include <ctime>
#include <netinet/in.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstdio>



struct Client{
    bool is_connected;
	std::time_t timeConnect;
    sockaddr_in adres;
    std::string buf;
};

class WebServer {
public:
    WebServer(const std::string& host, int port)
		:host_(host)
        ,port_(port)
    {}
    ~WebServer() = default;

    int start();
    void stop();

private:
    bool Listen(int tcp_fd,int n);
    void handlerClientBufTCP(int fd);
    std::string answerMessage(const std::string& msg);
    std::string host_;
    std::unordered_map<int, Client> client_;
    int port_;
    int totalClients = 0;
    bool isRunning;
};
