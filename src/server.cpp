#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <bits/stdc++.h>

std::vector<unsigned char> parse_qname(const unsigned char *buffer, int &offset)
{
    std::vector<unsigned char> qname;
    int jumped = -1;
    int pos = offset;

    while (true)
    {
        unsigned char len = buffer[pos];
        if ((len & 0xC0) == 0xC0)
        {
            // pointer
            uint16_t pointer;
            std::memcpy(&pointer, buffer + pos, 2);
            pointer = ntohs(pointer);
            pointer &= 0x3FFF;

            if (jumped == -1)
                offset = pos + 2;
            pos = pointer;
        }
        else if (len == 0)
        {
            qname.push_back(0);
            if (jumped == -1)
                offset = pos + 1;
            break;
        }
        else
        {
            qname.push_back(len);
            pos++;
            for (int i = 0; i < len; i++)
            {
                qname.push_back(buffer[pos]);
                pos++;
            }
        }
    }
    return qname;
}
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

        // Parse Header
        //  Extract ID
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

        //---Parse qd Count---
        uint16_t qdcount;
        std::memcpy(&qdcount, buffer + 4, 2);
        qdcount = ntohs(qdcount);

        int q_offset = 12;
        std::vector<std::vector<unsigned char>> questions;
        std::vector<uint16_t> qtypes, qclasses;

        for (int i = 0; i < qdcount; i++)
        {
            std::vector<unsigned char> qname = parse_qname((unsigned char *)buffer, q_offset);
            questions.push_back(qname);

            uint16_t qtype;
            std::memcpy(&qtype, buffer + q_offset, 2);
            qtype = ntohs(qtype);
            q_offset += 2;
            qtypes.push_back(qtype);

            uint16_t qclass;
            std::memcpy(&qclass, buffer + q_offset, 2);
            qclass = ntohs(qclass);
            q_offset += 2;
            qclasses.push_back(qclass);
        }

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
        uint16_t qdcount_net = htons(qdcount);
        std::memcpy(response + offset, &qdcount_net, 2);
        offset += 2;

        // ANCOUNT = 1
        uint16_t ancount = htons(qdcount);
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

        for (int i = 0; i < qdcount; i++)
        {
            std::memcpy(response + offset, questions[i].data(), questions[i].size());
            offset += questions[i].size();

            uint16_t qtype_net = htons(qtypes[i]);
            std::memcpy(response + offset, &qtype_net, 2);
            offset += 2;

            uint16_t qclass_net = htons(qclasses[i]);
            std::memcpy(response + offset, &qclass_net, 2);
            offset += 2;
        }

        //---Answer---
        for (int i = 0; i < qdcount; i++)
        {
            std::memcpy(response + offset, questions[i].data(), questions[i].size());
            offset += questions[i].size();

            uint16_t atype_net = htons(1); // A record
            std::memcpy(response + offset, &atype_net, 2);
            offset += 2;

            uint16_t aclass_net = htons(1); // IN
            std::memcpy(response + offset, &aclass_net, 2);
            offset += 2;

            uint32_t ttl = htonl(60);
            std::memcpy(response + offset, &ttl, 4);
            offset += 4;

            uint16_t rdlength = htons(4);
            std::memcpy(response + offset, &rdlength, 2);
            offset += 2;

            unsigned char rdata[4] = {8, 8, 8, 8}; // example IP
            std::memcpy(response + offset, rdata, 4);
            offset += 4;
        }

        // Send response
        if (sendto(udpSocket, response, sizeof(response), 0, reinterpret_cast<struct sockaddr *>(&clientAddress), sizeof(clientAddress)) == -1)
        {
            perror("Failed to send response");
        }
    }

    close(udpSocket);

    return 0;
}
