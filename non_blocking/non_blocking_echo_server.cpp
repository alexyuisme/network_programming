#include <sys/epoll.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <errno.h>
#include <vector>

class NonBlockingEchoServer {
private:
    int server_fd_;
    int epoll_fd_;

    void setNonBlocking(int fd) {
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    }
public:
    bool start(int port) {
           // 创建server socket
        server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
        setNonBlocking(server_fd_);
        
        // 设置SO_REUSEADDR
        int opt = 1;
        setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
        
        // 绑定
        struct sockaddr_in addr;
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        addr.sin_addr.s_addr = INADDR_ANY;
        bind(server_fd_, (struct sockaddr*)&addr, sizeof(addr));
        
        // 监听
        listen(server_fd_, SOMAXCONN);
        
        // 创建epoll实例
        epoll_fd_ = epoll_create1(0);
        
        // 添加server socket到epoll
        struct epoll_event event;
        event.events = EPOLLIN | EPOLLET; // 边缘触发
        event.data.fd = server_fd_;
        epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, server_fd_, &event);
        
        return true;       
    }

    void run() {
        std::vector<epoll_event> events(64);

        while (true) {
            int n = epoll_wait(epoll_fd_, events.data(), events.size(), -1);

            for (int i = 0; i < n; i++) {
                if (events[i].data.fd == server_fd_) {
                    // 接受新连接
                    while (true) {
                        int client_fd = accept(server_fd_, NULL, NULL);
                        if (client_fd == -1) {
                            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                                break; // 没有更多连接了
                            }
                            // 错误处理...
                            break;
                        }
                        
                        setNonBlocking(client_fd);
                        
                        // 添加客户端到epoll
                        struct epoll_event client_event;
                        client_event.events = EPOLLIN | EPOLLET;
                        client_event.data.fd = client_fd;
                        epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, client_fd, &client_event);
                    }
                } else {
                    // 处理客户端数据
                    int client_fd = events[i].data.fd;
                    
                    if (events[i].events & EPOLLIN) {
                        // 读取数据
                        char buffer[4096];
                        while (true) {
                            ssize_t len = recv(client_fd, buffer, sizeof(buffer), 0);
                            if (len > 0) {
                                // Echo回数据
                                send(client_fd, buffer, len, 0);
                            } else if (len == 0) {
                                // 连接关闭
                                close(client_fd);
                                epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, client_fd, NULL);
                                break;
                            } else if (errno == EAGAIN || errno == EWOULDBLOCK) {
                                // 没有更多数据了
                                break;
                            } else {
                                // 错误
                                close(client_fd);
                                epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, client_fd, NULL);
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
};