#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <sys/select.h>
#include <vector>

// to compile: $ g++ select_server.cpp -std=c++20 -o select_server
// to run: 
// On the server side: $ ./select_server
// On the client side: $ nc 127.0.0.1 8888

#define MAX_CLIENTS 10
#define BUFFER_SIZE 1024

int main() {
    int server_fd, max_sd, activity, new_socket;
    int client_socket[MAX_CLIENTS] = {0}; // 存储所有客户端socket的数组
    char buffer[BUFFER_SIZE]; // 数据缓冲区
    fd_set readfds; // 文件描述符集合（用于select())
    
    // Create server socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    
    // Set socket options
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    // Bind
    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(8888);
    bind(server_fd, (struct sockaddr*)&address, sizeof(address));
    
    // Listen
    /*
        listen(server_fd, 3); 这行代码是设置服务器socket进入监听状态

        -   函数原型

            int listen(int sockfd, int backlog);
    
        -   参数详解

            1.  server_fd

                -   之前创建的服务器socket文件描述符
                -   这个socket必须是已绑定(bind)到某个端口的

            2.  3 - backlog参数

                这个数字表示：内核为这个socket维护的等待连接队列的最大长度

                -   backlog = 3 的实际含义

                    两个队列

                    内核实际上维护两个队列：

                    客户端连接建立过程：
                    
                    1. SYN_RECEIVED队列（半连接队列）：收到SYN，等待完成三次握手
                    2. ESTABLISHED队列（全连接队列）：已完成三次握手，等待accept()

                    backlog = 3 通常指 ESTABLISHED队列的最大长度

            -   场景示例

                假设当前有多个客户端同时连接：

                时间线：
                1.  客户端A: SYN → 服务器 (进入半连接队列)
                2.  客户端B: SYN → 服务器 (进入半连接队列)
                3.  客户端A: 完成握手 → 移动到全连接队列[1]
                4.  客户端C: SYN → 服务器 (进入半连接队列)
                5.  客户端B: 完成握手 → 移动到全连接队列[2]
                6.  客户端D: SYN → 服务器 (进入半连接队列)
                7.  客户端C: 完成握手 → 移动到全连接队列[3] ← 队列已满！
                8.  客户端E: SYN → 服务器
                    如果半连接队列也满，这个SYN可能被忽略/拒绝

            -   实际工作流程

                // 服务器代码
                listen(server_fd, 3); // 设置队列大小为3

                while (true) {
                    // select() 检测到 server_fd 可读
                    if (FD_ISSET(server_fd, &readfds)) {
                        // 从全连接队列中取出一个客户端
                        new_socket = accept(server_fd, ...);
                        // accept() 调用后，队列长度减1
                    }
                }

            -   如果队列满了会怎样？

                -   全连接队列满：新完成的握手连接会被内核丢弃
                -   客户端可能收到 ECONNREFUSED (连接被拒绝) 错误
                -   或者连接会卡住，直到服务器调用 accept() 腾出空间

            -   重要注意事项

                1.  实际队列大小

                    # 查看Linux实际队列大小
                    cat /proc/sys/net/core/somaxconn  # 系统全局最大值

                    backlog值会被限制在 somaxconn 和系统的其他限制内。

                2.  现代系统的变化
                    
                    Linux 2.2之后：backlog指全连接队列的最大长度

                    半连接队列大小由 /proc/sys/net/ipv4/tcp_max_syn_backlog 控制

                3.  生产环境建议

                    // 好的实践
                    #define BACKLOG 128
                    listen(server_fd, BACKLOG);

                    // 或者使用系统最大值
                    listen(server_fd, SOMAXCONN);
    */
    listen(server_fd, 3);
    std::cout << "Multi-client server listening on port 8888..." << std::endl;
    
    while (true) {        
        // Clear socket set 清空集合
        /*
            FD_ZERO(&readfds);
        
            相当于：

            清空一个"待监控socket名单"
            之前： [socket1, socket3, socket5]
            之后： [空名单]

            -   readfds 是一个 fd_set 类型的位图（bitmap）
            -   每个bit代表一个文件描述符号
            -   FD_ZERO 将所有bit置0
        */
        FD_ZERO(&readfds);
        
        // Add server socket to set  - 添加服务器socket
        /*
            FD_SET(server_fd, &readfds)
        
            假设 server_fd = 3：

            位图变化：
            [00000000...] → [00010000...]
                            ↑ bit 3 被置1
            表示：监控文件描述符3（服务器socket）
        */
        FD_SET(server_fd, &readfds);


        // max_sd = server_fd - 记录最大描述符
        /*
            -   select()需要知道要检查的最大描述符号
            -   初始化为服务器socket的描述符
        */
        max_sd = server_fd;
        
        // Add client sockets to set
        /*
            循环添加所有客户端socket
        */
        for (int i = 0; i < MAX_CLIENTS; i++) {
            int sd = client_socket[i];
            if (sd > 0) {
                FD_SET(sd, &readfds);
            }
            if (sd > max_sd) {
                max_sd = sd;
            }
        }
        
        // Wait for activity on sockets
        activity = select(max_sd + 1, &readfds, NULL, NULL, NULL); // activity: select()返回的活动socket数量
        
        // If server socket has incoming connection
        if (FD_ISSET(server_fd, &readfds)) {
            socklen_t addrlen = sizeof(address);
            new_socket = accept(server_fd, (struct sockaddr*)&address, &addrlen); // new_socket: 新接受的客户端连接
            
            // Add new socket to array
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (client_socket[i] == 0) {
                    client_socket[i] = new_socket;
                    std::cout << "New client connected, socket fd: " << new_socket << std::endl;
                    break;
                }
            }
        }
        
        // Check client sockets for data
        for (int i = 0; i < MAX_CLIENTS; i++) {
            int sd = client_socket[i];
            if (FD_ISSET(sd, &readfds)) {
                // Read data
                int valread = read(sd, buffer, BUFFER_SIZE);
                if (valread == 0) {
                    // Client disconnected
                    std::cout << "Client disconnected, socket fd: " << sd << std::endl;
                    close(sd);
                    client_socket[i] = 0;
                } else {
                    // Echo back to client
                    buffer[valread] = '\0';
                    send(sd, buffer, strlen(buffer), 0);
                }
            }
        }
    }
    
    return 0;
}
