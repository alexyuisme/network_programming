#include <iostream>
#include <cstring>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>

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

    // Bind the socket to the multicast group
    if (bind(udpSocket, (struct sockaddr*)&multicastAddr, sizeof(multicastAddr)) == -1) {
        perror("bind");
        return 1;
    }

    // Join the multicast group
    struct ip_mreq mreq; // Declares a multicast request structure
    mreq.imr_multiaddr.s_addr = inet_addr(multicastGroup); // set the multicast group address to join
    mreq.imr_interface.s_addr = htonl(INADDR_ANY); // specify which network interface to use.
    //  IPPROTO_IP: IPv4 protocol level
    //  IP_ADD_MEMBERSHIP: Command to join a multicast group
    if (setsockopt(udpSocket, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq)) < 0) {
        perror("setsockopt");
        return 1;
    }

    // Receive and print multicast data
    char buffer[1024];
    int bytesRead = recvfrom(udpSocket, buffer, sizeof(buffer), 0, NULL, 0);
    if (bytesRead == -1) {
        perror("recvfrom");
        return 1;
    }

    buffer[bytesRead] = '\0';
    std::cout << "Received: " << buffer << std::endl;

    // Close the socket
    close(udpSocket);

    return 0;
}
