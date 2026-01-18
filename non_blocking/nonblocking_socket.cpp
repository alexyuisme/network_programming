#include <iostream>
#include <string>
#include <thread>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <cstring>

// to compile: g++ -std=c++20 -pthread nonblocking_socket.cpp -o nonblocking_socket
// to run: 
// On the server side: $ ./nonblocking_socket
// On the client side: $ echo "Hello UDP" | nc -u 127.0.0.1 8888

bool should_exit(false);

/**
 * 设置socket为非阻塞模式
 * @param fd socket文件描述符
 * @return 成功返回true，失败返回false
 */
bool setNonBlocking(int fd) {
    // 获取当前文件状态标志
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        std::cerr << "fcntl(F_GETFL) failed: " << strerror(errno) << std::endl;
        return false;
    }
    
    // 检查是否已经设置了非阻塞标志
    if (flags & O_NONBLOCK) {
        std::cout << "Socket is already non-blocking" << std::endl;
        return true;
    }
    
    // 设置非阻塞标志
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        std::cerr << "fcntl(F_SETFL) failed: " << strerror(errno) << std::endl;
        return false;
    }
    
    std::cout << "Successfully set socket to non-blocking mode" << std::endl;
    return true;
}

/**
 * 创建UDP套接字并绑定到指定地址
 * @param ip 绑定的IP地址
 * @param port 绑定的端口
 * @param non_blocking 是否设置为非阻塞模式
 * @return 成功返回socket文件描述符，失败返回-1
 */
int createAndBindUDPSocket(const std::string& ip, int port, bool non_blocking = true) {
    // 创建UDP套接字
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd == -1) {
        std::cerr << "Failed to create socket: " << strerror(errno) << std::endl;
        return -1;
    }
    
    // 设置SO_REUSEADDR选项，允许快速重启
    int reuse = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
        std::cerr << "Failed to set SO_REUSEADDR: " << strerror(errno) << std::endl;
        close(sockfd);
        return -1;
    }
    
    // 设置接收缓冲区大小（可选，但建议设置较大的值）
    int recv_buf_size = 1024 * 1024; // 1MB
    if (setsockopt(sockfd, SOL_SOCKET, SO_RCVBUF, &recv_buf_size, sizeof(recv_buf_size)) < 0) {
        std::cerr << "Failed to set SO_RCVBUF: " << strerror(errno) << std::endl;
        // 继续执行，不是致命错误
    }
    
    // 绑定地址
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    
    if (ip.empty() || ip == "0.0.0.0") {
        addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) <= 0) {
            std::cerr << "Invalid IP address: " << ip << std::endl;
            close(sockfd);
            return -1;
        }
    }
    
    if (bind(sockfd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        std::cerr << "Failed to bind socket: " << strerror(errno) << std::endl;
        close(sockfd);
        return -1;
    }
    
    std::cout << "Socket bound to " << ip << ":" << port << std::endl;
    
    // 设置为非阻塞模式
    if (non_blocking) {
        if (!setNonBlocking(sockfd)) {
            std::cerr << "Failed to set socket to non-blocking mode" << std::endl;
            close(sockfd);
            return -1;
        }
    }
    
    return sockfd;
}

/**
 * 测试非阻塞socket的接收函数
 */
void testNonBlockingReceive(int sockfd) {
    char buffer[1024];
    
    while (!should_exit) {
        struct sockaddr_in src_addr;
        socklen_t addr_len = sizeof(src_addr);
        
        ssize_t recv_len = recvfrom(sockfd, buffer, sizeof(buffer), 0,
                                   (struct sockaddr*)&src_addr, &addr_len);
        
        if (recv_len > 0) {
            // 成功接收到数据
            std::string data(buffer, recv_len);
            std::cout << "Received " << recv_len << " bytes from " 
                      << inet_ntoa(src_addr.sin_addr) << ":" 
                      << ntohs(src_addr.sin_port) << " - " 
                      << data << std::endl;
        } else if (recv_len == 0) {
            // UDP一般不会收到0，TCP表示连接关闭
            std::cout << "Connection closed" << std::endl;
            break;
        } else {
            if (errno == EWOULDBLOCK || errno == EAGAIN) {
                // 非阻塞模式下没有数据可读
                // std::cout << "No data available, would block" << std::endl;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            } else {
                // 真正的错误
                std::cerr << "recvfrom error: " << strerror(errno) << std::endl;
                break;
            }
        }
    }
}

/**
 * 使用select进行多路复用的例子
 */
void selectExample(int sockfd) {
    fd_set read_fds;
    struct timeval timeout;
    
    while (true) {
        FD_ZERO(&read_fds);
        FD_SET(sockfd, &read_fds);
        
        timeout.tv_sec = 1;  // 1秒超时
        timeout.tv_usec = 0;
        
        int ready = select(sockfd + 1, &read_fds, NULL, NULL, &timeout);
        
        if (ready == -1) {
            std::cerr << "select error: " << strerror(errno) << std::endl;
            break;
        } else if (ready == 0) {
            // 超时，没有数据可读
            std::cout << "Select timeout, no data available" << std::endl;
            continue;
        }
        
        // 检查socket是否可读
        if (FD_ISSET(sockfd, &read_fds)) {
            char buffer[1024];
            struct sockaddr_in src_addr;
            socklen_t addr_len = sizeof(src_addr);
            
            ssize_t recv_len = recvfrom(sockfd, buffer, sizeof(buffer), 0,
                                       (struct sockaddr*)&src_addr, &addr_len);
            
            if (recv_len > 0) {
                std::cout << "Received " << recv_len << " bytes via select" << std::endl;
            }
        }
    }
}

/**
 * 性能优化的setNonBlocking版本（避免不必要的系统调用）
 */
bool setNonBlockingOptimized(int fd) {
    static thread_local bool last_result = false;
    static thread_local int last_flags = -1;
    
    // 获取当前文件状态标志
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        std::cerr << "fcntl(F_GETFL) failed: " << strerror(errno) << std::endl;
        return false;
    }
    
    // 如果与上次状态相同且已经设置过，直接返回
    if (last_flags == flags && last_result) {
        return true;
    }
    
    last_flags = flags;
    
    // 检查是否已经设置了非阻塞标志
    if (flags & O_NONBLOCK) {
        last_result = true;
        return true;
    }
    
    // 设置非阻塞标志
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        std::cerr << "fcntl(F_SETFL) failed: " << strerror(errno) << std::endl;
        last_result = false;
        return false;
    }
    
    last_result = true;
    return true;
}

int main() {
    std::cout << "=== 非阻塞Socket示例 ===" << std::endl;
    
    // 示例1：创建并绑定非阻塞socket
    int sockfd = createAndBindUDPSocket("127.0.0.1", 8888);
    if (sockfd == -1) {
        return 1;
    }
    
    // 示例2：测试非阻塞接收
    std::cout << "\n=== 测试非阻塞接收 ===" << std::endl;
    std::cout << "启动一个线程来接收数据..." << std::endl;
    std::cout << "可以使用 nc -u 127.0.0.1 8888 命令发送测试数据" << std::endl;
    
    // 启动接收线程
    std::thread receiver([sockfd]() {
        testNonBlockingReceive(sockfd);
    });
    
    // 等待用户输入
    std::cout << "\n按Enter键退出..." << std::endl;
    std::cin.get();
    
    should_exit = true;
    if (receiver.joinable()) {
        receiver.join();
    }

    // 清理
    close(sockfd);
    
    return 0;
}
