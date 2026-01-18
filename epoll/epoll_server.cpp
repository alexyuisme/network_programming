#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/epoll.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define MAX_EVENTS 64
#define BUFFER_SIZE 4096
#define PORT 8888

// to compile: g++ epoll_server.cpp -std=c++20 -o epoll_server
// to run: 
// On the server side: $ ./epoll_server
// On the client side: $ nc 127.0.0.1 8888

// 设置文件描述符为非阻塞模式
int set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) return -1;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

// 处理客户端连接
void handle_client(int client_fd) {
    char buffer[BUFFER_SIZE];
    ssize_t bytes_read;
    
    // 水平触发模式：必须在while循环不断读取数据
    while (1) {
        bytes_read = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        
        if (bytes_read > 0) {
            buffer[bytes_read] = '\0';
            printf("[Server] Received from fd=%d: %s", client_fd, buffer);
            
            // Echo回客户端
            send(client_fd, buffer, bytes_read, 0);
        } else if (bytes_read == 0) {
            // 客户端关闭连接
            printf("[Server] Client fd=%d disconnected\n", client_fd);
            close(client_fd);
            break;
        } else {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                // 没有更多数据了
                break;
            } else {
                perror("recv error");
                close(client_fd);
                break;
            }
        }
    }
}

int main() {
    int server_fd, epoll_fd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len;
    struct epoll_event event, events[MAX_EVENTS];
    
    printf("=== Epoll Server Started ===\n");
    printf("Listening on port %d\n", PORT);
    printf("Use: telnet 127.0.0.1 %d  or  nc 127.0.0.1 %d\n", PORT, PORT);
    printf("Press Ctrl+C to stop server\n\n");
    
    // 1. 创建TCP socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket creation failed");
        exit(EXIT_FAILURE);
    }
    
    // 2. 设置socket选项
    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }
    
    // 3. 设置为非阻塞
    if (set_nonblocking(server_fd) < 0) {
        perror("set_nonblocking failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }
    
    // 4. 绑定地址
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);
    
    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }
    
    // 5. 监听
    if (listen(server_fd, SOMAXCONN) < 0) {
        perror("listen failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }
    
    // 6. 创建epoll实例
    epoll_fd = epoll_create1(0);
    if (epoll_fd == -1) {
        perror("epoll_create1 failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }
    
    // 7. 注册server socket到epoll
    event.events = EPOLLIN;  // 缓冲区有数据可读(默认水平触发)
    event.data.fd = server_fd;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_fd, &event) == -1) {
        perror("epoll_ctl failed");
        close(server_fd);
        close(epoll_fd);
        exit(EXIT_FAILURE);
    }
    
    printf("[Server] Epoll instance created with id: %d and server socket registered\n", epoll_fd);
    
    // 8. 主事件循环
    while (1) {
        int nfds = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
        if (nfds == -1) {
            perror("epoll_wait failed");
            break;
        }
        
        printf("[Epoll] %d event(s) ready\n", nfds);
        
        // 轮寻就绪数组
        for (int i = 0; i < nfds; i++) {
            // 9. 处理新连接
            if (events[i].data.fd == server_fd) {
                // 接受所有待处理的连接
                while (1) {
                    client_len = sizeof(client_addr);
                    int client_fd = accept(server_fd, 
                                         (struct sockaddr*)&client_addr,
                                         &client_len);
                    
                    if (client_fd == -1) {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            // 没有更多连接了
                            break;
                        } else {
                            perror("accept failed");
                            break;
                        }
                    }
                    
                    // 设置客户端socket为非阻塞
                    if (set_nonblocking(client_fd) < 0) {
                        perror("set_nonblocking client failed");
                        close(client_fd);
                        continue;
                    }
                    
                    // 注册客户端到epoll（使用边缘触发）
                    event.events = EPOLLIN | EPOLLET | EPOLLRDHUP;
                    event.data.fd = client_fd;
                    
                    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &event) == -1) {
                        perror("epoll_ctl client failed");
                        close(client_fd);
                        continue;
                    }
                    
                    printf("[Server] New connection: fd=%d, IP=%s:%d\n",
                           client_fd,
                           inet_ntoa(client_addr.sin_addr),
                           ntohs(client_addr.sin_port));
                    
                    // 发送欢迎消息
                    const char *welcome = "Welcome to epoll server! Type something and I'll echo it back.\n";
                    send(client_fd, welcome, strlen(welcome), 0);
                }
            } 
            // 10. 处理客户端数据
            else {
                int client_fd = events[i].data.fd;
                
                // 检查连接错误或关闭
                if (events[i].events & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) {
                    printf("[Server] Connection error/closed: fd=%d\n", client_fd);
                    epoll_ctl(epoll_fd, EPOLL_CTL_DEL, client_fd, NULL);
                    close(client_fd);
                    continue;
                }
                
                // 处理可读事件
                if (events[i].events & EPOLLIN) {
                    handle_client(client_fd);
                }
            }
        }
    }
    
    // 清理
    close(server_fd);
    close(epoll_fd);
    printf("[Server] Shutdown complete\n");
    
    return 0;
}