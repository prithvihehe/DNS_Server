#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <bits/stdc++.h>

int main()
{
    // Flush after every std::cout / std::cerr
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;

    // Disable output buffering
    setbuf(stdout, NULL);

    // You can use print statements as follows for debugging, they'll be visible when running tests.
    std::cout << "Logs from your program will appear here!" << std::endl;

    // Uncomment this block to pass the first stage
    int udpSocket;
    struct sockaddr_in clientAddress;

    udpSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (udpSocket == -1)
    {
        std::cerr << "Socket creation failed: " << strerror(errno) << "..." << std::endl;
        return 1;
    }

    // Since the tester restarts your program quite often, setting REUSE_PORT
    // ensures that we don't run into 'Address already in use' errors
    int reuse = 1;
    if (setsockopt(udpSocket, SOL_SOCKET, SO_REUSEPORT, &reuse, sizeof(reuse)) < 0)
    {
        std::cerr << "SO_REUSEPORT failed: " << strerror(errno) << std::endl;
        return 1;
    }

    sockaddr_in serv_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(2053),
        .sin_addr = {htonl(INADDR_ANY)},
    };

    if (bind(udpSocket, reinterpret_cast<struct sockaddr *>(&serv_addr), sizeof(serv_addr)) != 0)
    {
        std::cerr << "Bind failed: " << strerror(errno) << std::endl;
        return 1;
    }

    int bytesRead;
    char buffer[512];
    socklen_t clientAddrLen = sizeof(clientAddress);

    while (true)
    {
        // Receive data
        bytesRead = recvfrom(udpSocket, buffer, sizeof(buffer), 0, reinterpret_cast<struct sockaddr *>(&clientAddress), &clientAddrLen);
        if (bytesRead == -1)
        {
            perror("Error receiving data");
            break;
        }

        buffer[bytesRead] = '\0';
        std::cout << "Received " << bytesRead << " bytes: " << buffer << std::endl;

        // Extract ID
        uint16_t req_id;
        std::memcpy(&req_id, buffer, 2);
        req_id = ntohs(req_id);

        // Extract flags
        uint16_t req_flags;
        std::memcpy(&req_flags, buffer + 2, 2);
        req_flags = ntohs(req_flags);

        // Parsing
        uint16_t opcode = (req_flags >> 11) & 0xF;
        uint16_t rd = (req_flags >> 8) & 0x1;

        // Building response flags
        uint16_t qr = 1 << 15; // QR = 1 (response)
        uint16_t aa = 0 << 10; // AA = 0
        uint16_t tc = 0 << 9;  // TC = 0
        uint16_t ra = 0 << 7;  // RA = 0
        uint16_t z = 0 << 4;   // Z = 0

        // RCODE depends on OPCODE
        uint16_t rcode = (opcode == 0) ? 0 : 4;

        // Put it together
        uint16_t resp_flags = qr | (opcode << 11) | (rd << 8) | ra | rcode;
        resp_flags = htons(resp_flags);

        int q_offset = 12;

        std::vector<unsigned char> qname;
        while (buffer[q_offset] != 0)
        {
            int label_len = buffer[q_offset];
            qname.push_back(buffer[q_offset]);
            q_offset++;
            for (int i = 0; i < label_len; i++)
            {
                qname.push_back(buffer[q_offset]);
                q_offset++;
            }
        }

        qname.push_back(0x00);
        q_offset++;

        // Parse Qtype
        uint16_t qtype;
        std::memcpy(&qtype, buffer + q_offset, 2);
        qtype = ntohs(qtype);
        q_offset += 2;

        // Parse Class
        uint16_t qclass;
        std::memcpy(&qclass, buffer + q_offset, 2);
        qclass = ntohs(qclass);
        q_offset += 2;

        // Create an empty response
        // we need to make a dns header
        unsigned char response[512];
        int offset = 0;

        //---Header---
        uint16_t packet_id = htons(req_id);
        std::memcpy(response + offset, &packet_id, 2);
        offset += 2;

        // Flags: 0x8180 = std response
        std::memcpy(response + offset, &resp_flags, 2);
        offset += 2;

        // QDCOUNT
        uint16_t qdcount = htons(1);
        std::memcpy(response + offset, &qdcount, 2);
        offset += 2;

        // ANCOUNT = 1
        uint16_t ancount = htons(1);
        std::memcpy(response + offset, &ancount, 2);
        offset += 2;

        // NSCOUNT = 0
        uint16_t nscount = htons(0);
        std::memcpy(response + offset, &nscount, 2);
        offset += 2;

        // ARCOUNT = 0
        uint16_t arcount = htons(0);
        std::memcpy(response + offset, &arcount, 2);
        offset += 2;

        //---Question Section---

        std::memcpy(response + offset, qname.data(), qname.size());
        offset += qname.size();

        // Type: A(0x0001)
        uint16_t qtype_net = htons(qtype);
        std::memcpy(response + offset, &qtype_net, 2);
        offset += 2;

        // Class: IN (0x0001)
        uint16_t qclass_net = htons(qclass);
        std::memcpy(response + offset, &qclass_net, 2);
        offset += 2;

        //---Answer---
        std::memcpy(response + offset, qname.data(), (qname.size()));
        offset += qname.size();

        // Type = A
        std::memcpy(response + offset, &qtype_net, 2);
        offset += 2;

        // CLASS: IN
        std::memcpy(response + offset, &qclass_net, 2);
        offset += 2;

        // TTL = 60s;
        uint32_t ttl = htons(60);
        std::memcpy(response + offset, &ttl, 4);
        offset += 4;

        // ipv4 addr length;
        uint16_t rdlength = htons(4);
        std::memcpy(response + offset, &rdlength, 2);
        offset += 2;

        // RDATA = 8.8.8.8
        unsigned char rdata[4] = {8, 8, 8, 8};
        std::memcpy(response + offset, rdata, 4);
        offset += 4;

        // Send response
        if (sendto(udpSocket, response, sizeof(response), 0, reinterpret_cast<struct sockaddr *>(&clientAddress), sizeof(clientAddress)) == -1)
        {
            perror("Failed to send response");
        }
    }

    close(udpSocket);

    return 0;
}
