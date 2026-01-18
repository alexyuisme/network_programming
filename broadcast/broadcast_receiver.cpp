#include <iostream>
#include <cstring>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>

int main() {
    const int broadcastPort = 12345;

    // Create a UDP socket
    int udpSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (udpSocket == -1) {
        perror("socket");
        return 1;
    }

    // Set up the broadcast address
    struct sockaddr_in broadcastAddr;
    memset(&broadcastAddr, 0, sizeof(broadcastAddr));
    broadcastAddr.sin_family = AF_INET;
    broadcastAddr.sin_addr.s_addr = htonl(INADDR_ANY); // Listen on all available network interfaces
    broadcastAddr.sin_port = htons(broadcastPort);

    // Bind the socket to the broadcast address
    if (bind(udpSocket, (struct sockaddr*)&broadcastAddr, sizeof(broadcastAddr)) == -1) {
        perror("bind");
        return 1;
    }

    // Receive broadcast messages
    char buffer[1024];
    int bytesRead = recvfrom(udpSocket, buffer, sizeof(buffer), 0, NULL, 0);
    if (bytesRead == -1) {
        perror("recvfrom");
        return 1;
    }

    buffer[bytesRead] = '\0';
    std::cout << "Received broadcast message: " << buffer << std::endl;

    // Close the socket
    close(udpSocket);

    return 0;
}
