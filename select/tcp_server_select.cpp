#include <sys/socket.h>
#include <netinet/in.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>

#include <iostream>
#include <cstring>
#include <string>

#define BUFFER_LEN      4096

// select 实现 TCP 服务器
/*
    -   使用 FD_ZERO 和 FD_SET 宏来初始化和设置文件描述符集合。
    -   传入相关参数，循环调用 select 函数。
    -   select 返回后，可以通过循环检查文件描述符集合来确定哪些
        文件描述符就绪，并进行相应的处理。
*/

class TcpServerSelect {
private:
    enum class IoMode : uint8_t
    { 
        Blocking, NonBlocking
    };
public:
    TcpServerSelect() : port_(8888), listen_block_(20), listen_fd_(-1), 
                        io_mode_(IoMode::Blocking), is_finished_(false) {}
    
    int initializer() {
        if (listen_fd_ > 0) {
            std::cout << "The listening port already exists. listen fd " << listen_fd_ << std::endl;
            return 0;
        }

        // 1. Create socket
        listen_fd_ = socket(AF_INET, SOCK_STREAM, 0);
        if (listen_fd_ == -1) {
            std::cout << "socket return " << errno << ", " << strerror(errno) << std::endl;
            return -1;
        }

        // 2. Set the port and bind it.
        sockaddr_in server_addr;
        memset(&server_addr, 0, sizeof(sockaddr_in));
        server_addr.sin_family = AF_INET;
        server_addr.sin_addr.s_addr = INADDR_ANY; // bind ip address.
        server_addr.sin_port = htons(port_);

        if (bind(listen_fd_, (sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
            std::cout << "bind return " << errno << ", " << strerror(errno) << std::endl;
            return -2;
        }

        if (io_mode_ == IoMode::NonBlocking) {
            // set nonblock mode.
            if (setIoMode(listen_fd_, IoMode::NonBlocking) == false) {
                return -3;
            }
        }

        // 3. listening port.
        if (listen(listen_fd_, listen_block_) == -1) {
            std::cout << "listen return " << errno << ", " << strerror(errno) << std::endl;
            return -4;
        }

        std::cout << "server listening port " << port_ << std::endl;
        return 0;
    }

    void run() {
        if (listen_fd_ < 0) {
            std::cout << "Initialization not completed." << std::endl;
            return;
        }

        fd_set wfds, rfds, exceptfds;
        FD_ZERO(&wfds);
        FD_ZERO(&exceptfds);
        FD_ZERO(&rfds);
        FD_SET(listen_fd_, &rfds);

        struct timeval timeout;
        // 设置超时时间
        timeout.tv_sec = 5; // 5秒
        timeout.tv_usec = 0;
        
        // 小技巧：通过中间变量将判断位和修改位分开。
        fd_set wset, rset;

        // 遍历多少个fd
        int max_fd = listen_fd_;

        while (!is_finished_) {
            // 4. select
            wset = wfds;
            rset = rfds;
            // 注意，这里的参数是使用的rset和wset，将判断位和修改位分开。
            int ret = select(max_fd + 1, &rset, &wset, &exceptfds, &timeout);
            if (ret == 0) {
                continue;
            }

            if (ret < 0) {
                std::cout << "select return error: " << errno << ". " << strerror(errno) << std::endl;
                continue;
            }

            if (FD_ISSET(listen_fd_, &rset))
                acceptConnect(max_fd, rfds);

            for (int i = listen_fd_ + 1; i <= max_fd; ++i) {
                if (FD_ISSET(i, &rset))
                    recvData(i, wfds, rfds);
                else if (FD_ISSET(i, &wset))
                    sendData(i, wfds, rfds);
            }
        }

        close(listen_fd_);
        listen_fd_ = -1;
    }

protected:
    bool setIoMode(int fd, IoMode mode) {
        int flag = fcntl(fd, F_GETFL, 0);
        if (flag == -1) {
            std::cout << "fcntl get flags return " << errno << ", " << strerror(errno) << std::endl;
            return false;
        }

        flag |= static_cast<int>(mode);

        if (fcntl(fd, F_SETFL, flag) == -1) {
            std::cout << "fcntl set flags return " << errno << ", " << strerror(errno) << std::endl;
            return false;
        }

        return true;
    }

    void acceptConnect(int& max_fd, fd_set& rfds) {
        // 4. accept connect.
        sockaddr_in client_addr;
        memset(&client_addr, 0, sizeof(client_addr));
        socklen_t clienLen = sizeof(client_addr);
        int clientfd = accept(listen_fd_, (sockaddr *)&client_addr, &clienLen);
        if (clientfd == -1) {
            std::cout << "accept return " << errno << ", " << strerror(errno) << std::endl;
            return;
        }
        std::cout << "client fd " << clientfd << std::endl;

        FD_SET(clientfd, &rfds);
        if (clientfd > max_fd)
            max_fd = clientfd;
    }

    void recvData(int client_fd, fd_set& wfds, fd_set& rfds) {
        // 6. recv message
        char buffer[BUFFER_LEN];
        int ret = recv(client_fd, buffer, BUFFER_LEN, 0);
        if (ret == 0) {
            std::cout << "client " << client_fd << " connection dropped" << std::endl;
            close(client_fd);
            // clear read ready.
            FD_CLR(client_fd, &rfds);
            return;
        } else if (ret == -1) {
            std::cout << "recv buffer return " << errno << ", " << strerror(errno) << std::endl;
            return;
        }

        std::cout << "recv buffer from client "<< client_fd << ": " << buffer << std::endl;
        str_data_ = buffer;
        FD_CLR(client_fd, &rfds);
        // set fd send data ready.
        FD_SET(client_fd, &wfds);
    }

    void sendData(int client_fd, fd_set& wfds, fd_set& rfds) {
        if (str_data_.empty())
            str_data_ = "Hello, Client!";
        // 5. send message.
        if (send(client_fd, str_data_.c_str(), str_data_.size(), 0) == -1) {
            std::cout << "send buffer return " << errno << ", " << strerror(errno) << std::endl;
            return;
        }
        // clear write fd
        FD_CLR(client_fd, &wfds);
        // set fd send data ready.
        FD_SET(client_fd, &rfds);
    }

protected:
    short port_;
    int listen_block_;
    int listen_fd_;
    IoMode io_mode_;
    bool is_finished_;
    std::string str_data_;
};

int main(int argc, char**argv) {
    TcpServerSelect server;
    if (server.initializer() != 0)
        return -1;
    server.run();
    
    return 0;
}