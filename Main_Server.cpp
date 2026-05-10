#include <bits/stdc++.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/types.h>
using namespace std;

#define SERVER_PORT 8080

#include <sys/socket.h>
#include <vector>

// This is the function the compiler is looking for!
// it is used to send file descriptors
void send_fd(int socket_to_room, int fd_to_send)
{
    struct msghdr msg = {0};
    char buf[CMSG_SPACE(sizeof(int))];
    memset(buf, 0, sizeof(buf));

    struct iovec io = {.iov_base = (void *)"ABC", .iov_len = 3}; // Dummy data
    msg.msg_iov = &io;
    msg.msg_iovlen = 1;
    msg.msg_control = buf;
    msg.msg_controllen = sizeof(buf);

    struct cmsghdr *cmsg = CMSG_FIRSTHDR(&msg);
    cmsg->cmsg_level = SOL_SOCKET;
    cmsg->cmsg_type = SCM_RIGHTS; // This says: "I am sending a File Descriptor"
    cmsg->cmsg_len = CMSG_LEN(sizeof(int));

    *((int *)CMSG_DATA(cmsg)) = fd_to_send;

    if (sendmsg(socket_to_room, &msg, 0) < 0)
    {
        perror("send_fd failed");
    }
}

int main()
{
    // A map to store which child Server is handling which room so that people can join the room
    unordered_map<int, int> m;

    // creating these socks to store the file descriptor (like an special id for that socket | pointer)
    int server_sock, client_sock;

    // structures to store the address of client and server socket
    struct sockaddr_in server_addr, client_addr;

    // stores the maximum data a variable of type sockaddr_in can store
    socklen_t addr_len = sizeof(struct sockaddr_in);

    // creates a socket and storing the fd in server_sock and it is connected to the process but not visible to the others
    // AF_INET = address family internet (tells to use ipv4 or ipv6) and 0 means to select the correct Transport layer protocol
    // which is TCP here
    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0)
    {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    // to make it visible to the others we give it address
    memset(&server_addr, 0, sizeof(server_addr)); // Initialize the structure to zero to avoid garbage values
    server_addr.sin_family = AF_INET;             // Address family - AF_INET for IPv4
    server_addr.sin_addr.s_addr = INADDR_ANY;     // Accept from any interface
    server_addr.sin_port = htons(SERVER_PORT);    // Server port
    /* Host TO Network Short - converts the unsigned short integer hostshort from host byte order to network byte order. Different CPU architectures store multi-byte numbers differently:
        - Little-endian (x86, ARM): least-significant byte first
        - Big-endian (some older CPUs): most-significant byte first

    Network byte order is always big-endian, no matter what machine you’re on.

    So before sending numbers like port numbers over the network, we must convert them.

    It can be used safely on all systems.
    */

    // give the address to the server socket so it is now visible to the others
    if (bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        perror("Bind failed");
        exit(EXIT_FAILURE);
    }

    // Get and print server IP and port
    getsockname(server_sock, (struct sockaddr *)&server_addr, &addr_len);
    // ntoa(network to ascii) and ntohs(network to host short)
    cout << "Server listening on IP : " << inet_ntoa(server_addr.sin_addr) << " and port : " << ntohs(server_addr.sin_port) << endl;

    // Step 3: Listen for incoming connections
    if (listen(server_sock, 50) < 0)
    {
        perror("Listen failed");
        exit(EXIT_FAILURE);
    }

    // TO MAKE IT MORE RIGID YOU CAN SEND SOME MESSAGE FROM THE CHILD_SERVER WHEN THE GAME IS OVER SO WE CAN CLOSE THE SOCKET
    // WELL ON THIS SIZE AS
    while (1)
    { // Accept multiple clients in a loop

        // Accept incoming connection
        client_sock = accept(server_sock, (struct sockaddr *)&client_addr, &addr_len);

        if (client_sock < 0)
        {
            perror("Accept failed");
            continue;
        }

        // send the first message to ask whether to join a room or create
        // save his response
        char buffer[4];
        // we do -1 to save space to add the null pointer
        int bytes_recv = recv(client_sock, buffer, sizeof(buffer) - 1, 0);

        // if no reply then error
        if (bytes_recv <= 0)
        {
            cout << "Some Error Occured Please try again." << endl;
            continue;
        }

        // put the null pointer
        buffer[bytes_recv] = '\0';

        // there was some problem occuring most probably some newline character so just use first 3 characters
        string reply = "";

        for (int i = 0; i < 3; i++)
        {
            reply += buffer[i];
        }

        if (reply == "Yes")
        {
            /* we will create a socket Pair because the Player will connect to the Main_Server but how does it know where is the
                room or the Child_Server so we have to transfer this Child_fd to the child Server which is the way i am using
                or else you can tell the Player the address of the Child_Server and then it can connect which is tiresome

               so the only server anyone can reach is the MAIN SERVER
               then i will forward the socket to the CHILD SERVER through the SOCKET PAIR
            */
            // these are file descriptors
            int sp[2]; // sp[0] is for Parent, sp[1] is for Child
            // Create a bidirectional Unix Domain Socket pair
            if (socketpair(AF_UNIX, SOCK_STREAM, 0, sp) == -1)
            {
                perror("socketpair failed");
                continue;
            }

            // ask him for the number of players
            int player_count;
            int bytes_recv2 = recv(client_sock, (void *)&player_count, sizeof(player_count), 0);

            if (bytes_recv2 <= 0)
            {
                cout << "Some Error Occured Please try again." << endl;
                continue;
            }

            // creates a child process
            int pid = fork();

            if (pid == 0)
            {
                // close the accept sock in child process
                close(server_sock);
                close(sp[0]);

                // overwrites the child process
                execlp("./Child_Server",
                       "./Child_Server",
                       // sending the file descriptors
                       to_string(sp[1]).c_str(),       // this will act as the room ID sp[1]
                       to_string(client_sock).c_str(), // must be char* so use .c_str()
                       to_string(player_count).c_str(),
                       NULL);
            }
            else
            {
                // Close client socket
                close(client_sock);
                close(sp[1]);
                // I am stating ROOM ID = sp[1] i.e Socket Pair on the CHILD SERVER side
                m[sp[1]] = sp[0];
            }
        }
        else
        {
            // store the room he wants to join
            int roomId;
            int bytes_recv2 = recv(client_sock, (void *)&roomId, sizeof(roomId), 0);

            if (bytes_recv2 <= 0)
            {
                cout << "Some Error Occured Please try again." << endl;
                continue;
            }

            // we will be doing socket forwarding since there is no other way we can make this guy join that child server room
            // since we have only 1 public IP
            if (m.find(roomId) != m.end())
                send_fd(m[roomId], client_sock);
            else
            {
                cout << "Wrong RoomId" << endl;
            }
            close(client_sock);
        }
    }

    //  Close server socket (not reached in infinite loop)
    close(server_sock);
    return 0;
}
