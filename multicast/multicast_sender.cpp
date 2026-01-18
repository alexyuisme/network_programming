#include <iostream>
#include <cstring>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>

/*
    -   unicast 单播

        takes too much bandwidth from the sender.

    -   brodcast 广播

        takes too much bandwidth of the whole network; also receivers need 
        to do filtering if the are not interested in receiving those traffics.

    -   multicast 组播

        Multicast traffic is very efficient. This time, we only have two hosts 
        that are interested in receiving the video stream. The video server 
        will only send the packets once. The switches and routers will only 
        forward traffic to the hosts that want to receive it. This reduces the 
        load of the video server and network traffic in general.

        When using unicast, each additional host will increase the load and 
        traffic rate. With multicast, it will remain the same:

    -   What about the Internet?

        What about the Internet? Since multicast is so much more efficient than 
        unicast, large companies like Netflix and YouTube must use this to 
        stream videos, right? Unfortunately, multicast on the Internet has 
        never really been implemented. These large video companies use LOTS of 
        unicast traffic to deliver videos to their customers. The only place 
        where you might see multicast on the Internet is your local ISP. They 
        typically use multicast for IPTV to deliver video to their own customers.

        互联网公司例如Netflix, Youtube很少使用组播. 它们大量地使用单播. 你在家里
        能看到组播的是本地ISP提供的网络电视

    -   IGMP - layer 3 protocol - Internet Group 互联网组管理协议

        -   作用1

            IGMP用来在接收者主机和直接相邻的组播路由器之间建立和维护组播组成员的
            关系。

        -  作用2

            IGMP通过在接收者主机和组播路由器之间交互IGMP报文实现组成员管理功能，
            IGMP报文封装在IP报文中。            

        There a number of components that we require:

        1.  224.0.0.0 to 239.255.255.255.

            These addresses are only used as destination addresses, not as 
            source addresses. The source IP address will be the device sending 
            the multicast traffic, for example, the video server.

            When a router receives multicast traffic, somehow, it has to know 
            if anyone is interested in receiving the multicast traffic.

            路由器当收到的网络流之后需要知道谁会感兴趣

            记得IGMP是IP层的协议. 它会把一个包从一个路由器传向另一个路由器
            
            Hosts that want to receive multicast traffic will use the IGMP 
            protocol to tell the router which multicast traffic they want to 
            receive.

            对traffic感兴趣的host需要使用IGMP告诉路由器我很需要接收这个流

        2.  IGMP snooping - IGMP窥探

            Our router knows it has to forward the multicast traffic since a 
            host used IGMP to tell the router it is interested. Once the 
            multicast traffic arrives at the switch, we have another problem. 
            Switches learn MAC addresses by looking at the source address of 
            an Ethernet frame. Since we use multicast addresses only for the 
            destination, how is the switch supposed to learn where to forward 
            multicast traffic to?

            路由器接收到traffic之后到达交换机, 交换机会知道Ethernet包的源Mac地址, 
            交换机如何把traffic引流到需要接收的主机呢?
            
            To help the switch figure out where to forward multicast traffic, 
            we can use IGMP snooping. The switch will “listen” to IGMP messages 
            between the host(s) and router to figure out where it should 
            forward multicast traffic. There’s also a Cisco proprietary protocol 
            called CGMP (Cisco Group Management Protocol) that can be used 
            between switches and routers. The router will then be able to 
            inform the switch where to forward multicast traffic. Unlike IGMP 
            snooping, CGMP isn’t used much.

            交换机会一直监听router以及hosts的交换信息, 然后会判断到底这个哪一个
            主机会接收这个流. 

            -   With unicast routing, each router advertisers its directly 
                connected interfaces in a routing protocol. Routers who receive 
                unicast packets only care about the destination address. They 
                check the routing tables, find the outgoing interface, and 
                forward the packets to the destination. With multicast routing, 
                things are not that simple…the destination is a multicast group 
                address, and the multicast packets have to be forwarded to 
                multiple receivers throughout the network.

            -   To accomplish this, we use a multicast routing protocol:

                -   DVMRP (Distance Vector Multicast Routing Protocol)
                -   MOSPF (Multicast Open Shortest Path First)
                -   

    -   Reserved Address

        Multicast addresses are divided into several ranges for different 
        purposes. For example: 

        -   In IPv4, addresses in the range 224.0.0.0 to 239.255.255.255 are 
            reserved for multicast.

        -   In IPv6, multicast addresses are in the range ff00::/8.

    -   UDP only

        Multicast only supports UDP traffic, so we cannot use the advantage of 
        TCP, like windering and acknowledgments.
*/

int main() {
    const char* multicastGroup = "239.0.0.1"; // Multicast group address
    const int multicastPort = 12345; // Multicast group port

    // Create a UDP socket
    int udpSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (udpSocket == -1) {
        perror("socket");
        return 1;
    }

    // Set up multicast group information
    struct sockaddr_in multicastAddr;
    memset(&multicastAddr, 0, sizeof(multicastAddr));
    multicastAddr.sin_family = AF_INET;
    multicastAddr.sin_addr.s_addr = inet_addr(multicastGroup);
    multicastAddr.sin_port = htons(multicastPort);

    // Enable sending multicast data
    int enable = 1;
    if (setsockopt(udpSocket, IPPROTO_IP, IP_MULTICAST_TTL, &enable, sizeof(enable)) < 0) {
        perror("setsockopt");
        return 1;
    }

    // Send multicast data
    const char* message = "Hello, Multicast World!";
    if (sendto(udpSocket, message, strlen(message), 0, (struct sockaddr*)&multicastAddr, sizeof(multicastAddr)) == -1) {
        perror("sendto");
        return 1;
    }

    // Close the socket
    close(udpSocket);

    return 0;
}
