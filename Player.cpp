// client server on different hosts
#include <bits/stdc++.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <thread>
// #include <ncurses.h>
#include <atomic>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/types.h>
using namespace std;

atomic<int> stop(0);

/*
    Some Error can Occured since i Haven't included any check for if wrong names are entered
*/

void recv_and_Print(int sock)
{
    char buffer[5000];

    while (stop.load() == 0)
    {
        memset(buffer, 0, sizeof(buffer)); // Clear the buffer
        int bytesRecv = recv(sock, buffer, sizeof(buffer) - 1, 0);

        if (bytesRecv <= 0)
        {
            break;
        }

        buffer[bytesRecv] = '\0';
        string msg = buffer;

        // this helps us to quit through the while loop and the blocking Recv
        if (msg == "//00x2_QUIT")
        {
            stop.store(1);
            cout << "PRESS ENTER TO START THE GAME." << endl;
        }
        else
        {
            cout << buffer << endl;
        }
    }
}

void recv_and_Print_2(int sock)
{
    char buffer[5000];

    while (stop.load() == 0)
    {
        memset(buffer, 0, sizeof(buffer)); // Clear the buffer
        int bytesRecv = recv(sock, buffer, sizeof(buffer) - 1, 0);

        if (bytesRecv <= 0)
        {
            break;
        }

        buffer[bytesRecv] = '\0';
        string msg = buffer;

        if (msg == "//00x2_QUIT")
        {
            stop.store(1);
            cout << "Press Enter to start the VOTING PHASE : " << endl;
        }
        else
        {
            cout << buffer << endl;
        }
    }
}

int main()
{
    // to store the fd(pointer) of socket
    int sock;

    // to store address of socket
    struct sockaddr_in server_addr, client_addr;

    // max length we can store in varible of type sockaddr_in
    socklen_t addr_len = sizeof(struct sockaddr_in);

    // Create socket
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
    {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    // Specify server address
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(8080);
    // we do inet_pton so as to convert ip into bits
    inet_pton(AF_INET, "172.30.218.163", &server_addr.sin_addr);

    // Connect to server
    // connect by itself give ip and port number to the client socket before connecting
    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        perror("Connect failed");
        exit(EXIT_FAILURE);
    }

    // Get and print client IP and port
    getsockname(sock, (struct sockaddr *)&client_addr, &addr_len);
    cout << "Client is using local IP : " << inet_ntoa(client_addr.sin_addr) << " and port : " << ntohs(client_addr.sin_port) << endl;

    // Get and print server IP and port
    getpeername(sock, (struct sockaddr *)&server_addr, &addr_len);
    cout << "Connected to server at IP : " << inet_ntoa(server_addr.sin_addr) << " and port : " << ntohs(server_addr.sin_port) << endl;

    // ask either to Join or create the room

    cout << "Do you want to create a Room (Yes or No) : ";
    string ans = "";
    cin >> ans;

    send(sock, ans.c_str(), strlen(ans.c_str()), 0);

    if (ans == "Yes")
    {
        cout << "How many players will play the Game : ";
        int player_count;
        cin >> player_count;

        // send the player count
        send(sock, (void *)&player_count, sizeof(player_count), 0);

        // receive the room id
        int roomId;
        int bytes_recv = recv(sock, (void *)&roomId, sizeof(roomId), 0);

        cout << "The Room Id is : " << roomId << endl;
    }
    else
    {
        cout << "Give the Room Id you want to Join : ";

        int Id;
        cin >> Id;

        send(sock, (void *)&Id, sizeof(Id), 0);
    }

    // now he has joined but the game hasnt started so he can talk freely
    // *******************do multithreading******************************
    thread recv_thread(recv_and_Print, sock);

    // this will be used to take input and send messages to the Child_Server which will further relay it to everyone
    while (stop.load() == 0)
    {
        string inp;
        getline(cin, inp);

        if (stop.load() == 1)
            break;

        send(sock, inp.c_str(), strlen(inp.c_str()), 0);
    }

    // close the thread
    if (recv_thread.joinable())
    {
        recv_thread.join();
    }

    // decide the names
    cout << "Give your Player Name : ";
    string name;
    cin >> name;

    send(sock, name.c_str(), strlen(name.c_str()), 0);

    // find out what role was assigned to us
    char roles[20];
    int bytesRecvR = recv(sock, roles, sizeof(roles), 0);

    if (bytesRecvR <= 0)
    {
        cout << "Some error occured" << endl;
        return 1;
    }

    roles[bytesRecvR] = '\0';

    cout << "Your Role in this game is : " << '[' << roles << ']' << endl;

    // now start the game using 2 stages day and night
    cout << endl;
    cout << "The Game has started be ready to 'HUNT' or 'BE HUNTED' ...\n" << endl;

    // this is the game loop it keeps going on until one side wins
    // *********************************************************//
    // these 2 varibles are used to decide the stopping (winning) condtition
    int cntMafia = 0;
    int cntNonMafia = 0;
    while (true)
    {
        // Night stage
        cout << "The Night has started and everyone is sleeping\n" << endl;

        // Role of the mafia stage
        string x = roles;
        if (x == "MAFIA")
        {
            char buffer[500];
            cout << "All the Mafia's wake and Decide Whom You want to KILL\n" << endl;

            int bytesRecv = recv(sock, buffer, sizeof(buffer), 0);

            if (bytesRecv <= 0)
            {
                cout << "Some error has occured so you are out of the Game" << endl;
                return 1;
            }

            buffer[bytesRecv] = '\0';

            // this is the name of people MAFIA can kill
            cout << buffer << endl;

            cout << "You have 5 Min to talk and decide whom to kill" << endl;

            // all alive mafia talking to decide to kill someone
            stop.store(0);

            // We use this 2 function here because we want a different message that is voting phase started
            // create the thread
            thread recv_thread_M(recv_and_Print_2, sock);

            while (stop.load() == 0)
            {
                string inp;
                getline(cin, inp);

                // add the name
                // inp=name+" : "+inp;

                if (stop.load() == 1)
                    break;

                send(sock, inp.c_str(), strlen(inp.c_str()), 0);
            }

            // terminate the thread
            if (recv_thread_M.joinable())
            {
                recv_thread_M.join();
            }

            // take the vote now
            cout << "Write the name you want to Vote for to be KILLED : ";
            string vote;
            cin >> vote;

            send(sock, vote.c_str(), strlen(vote.c_str()), 0);
        }
        else if (x == "DOCTOR")
        {
            int al = 0; // 1 means alive

            int bytesRecv2 = recv(sock, (void *)&al, sizeof(al), 0);

            if (bytesRecv2 <= 0)
            {
                cout << "Some Error Occured" << endl;
                return 1;
            }

            // we use this 'al' varialble because if MAFIA initially killed the doctor then doctor phase will get stuck here and 
            // not go to the day phase 
            if (al == 1)
            {
                char buffer[500];

                int bytesRecv = recv(sock, buffer, sizeof(buffer) - 1, 0);

                if (bytesRecv <= 0)
                {
                    cout << "Some error Occured" << endl;
                    return 1;
                }

                buffer[bytesRecv] = '\0';

                cout << buffer << endl;

                cout << "vote for the guy to be SAVED : " << endl;
                string name;
                cin >> name;
                send(sock, name.c_str(), strlen(name.c_str()), 0);
            }
        }
        else if (x == "DETECTIVE")
        {
            int al = 0; // 1 means alive

            int bytesRecv2 = recv(sock, (void *)&al, sizeof(al), 0);

            if (bytesRecv2 <= 0)
            {
                cout << "Some Error Occured" << endl;
                return 1;
            }

            // Same as we did for the Doctor 
            if (al == 1)
            {
                char buffer[500];
                int bytesRecv = recv(sock, buffer, sizeof(buffer) - 1, 0);

                if (bytesRecv <= 0)
                {
                    cout << "Error occured" << endl;
                    return 1;
                }

                buffer[bytesRecv] = '\0';

                cout << buffer << endl;

                cout << "Vote for the Name you want to know the Role of : " << endl;

                string giveName;
                cin >> giveName;

                send(sock, giveName.c_str(), strlen(giveName.c_str()), 0);

                char buffer2[500];
                int bytesRecv2 = recv(sock, buffer2, sizeof(buffer2) - 1, 0);

                if (bytesRecv2 <= 0)
                {
                    cout << "Error occured" << endl;
                    return 1;
                }

                buffer2[bytesRecv2] = '\0';
                
                // this specifies the Role of the Player
                // M : Mafia, Doc : Doctor, Det : Detective, Vil : Villager
                cout << buffer2 << endl;
            }
        }

        // the day starts the full on chatting begins now between all the players
        // check if he is dead or still alive
        // if dead then just make him quit the game (can be modified to include other chat for dead players)
        char buffer[500];
        int bytesR = recv(sock, buffer, sizeof(buffer) - 1, 0);
        cout << "\nIts DAY TIME you are free to ***CHAT*** and decide who is the KILLER \n" << endl;

        if (bytesR <= 0)
        {
            cout << "Some Error Occured" << endl;
            return 1;
        }

        buffer[bytesR] = '\0';

        // this displays the guy who was killed by the MAFIA and the guy who was saved by the DOCTOR
        cout << buffer << endl;

        int alive = 0;
        int aliveCheck = recv(sock, (void *)&alive, sizeof(alive), 0);
        // check if you are alive or not if you are killed by mafia and not saved by the DOC then quit

        if (aliveCheck <= 0)
        {
            cout << "Some Error Occured" << endl;
            return 1;
        }

        if (alive == 1)
        {
            // start the live chat for voting
            // we are gonna run a thread for recv and send
            stop.store(0);

            // start the thread for all chatting
            thread chat_thread(recv_and_Print_2, sock);

            while (stop.load() == 0)
            {
                string inp;
                getline(cin, inp);

                // add the name
                // inp=name+" : "+inp;

                if (stop.load() == 1)
                    break;

                send(sock, inp.c_str(), strlen(inp.c_str()), 0);
            }

            // terminate the thread
            if (chat_thread.joinable())
            {
                chat_thread.join();
            }

            // voting started
            // recv the name list
            char buffer[500];
            int bytesRecv = recv(sock, buffer, sizeof(buffer) - 1, 0);

            if (bytesRecv <= 0)
            {
                cout << "I am fucked" << endl;
                return 1;
            }

            buffer[bytesRecv] = '\0';

            cout << buffer << endl;

            cout << "Vote for Someone You want to EJECT : " << endl;

            string vote;
            cin >> vote;

            send(sock, vote.c_str(), strlen(vote.c_str()), 0);

            char eject[50];
            int bytesRecv2 = recv(sock, eject, sizeof(eject) - 1, 0);

            if (bytesRecv2 <= 0)
            {
                cout << "Lulli some error" << endl;
                return 1;
            }

            // receive the actuall person who was ejected according to the votes
            eject[bytesRecv2] = '\0';

            cout << eject << endl;

            // check if still alive due to the ejection if you are ejected then quit
        
            int stillALive = 0; // 0  means not alive

            int bytesRecv3 = recv(sock, (void *)&stillALive, sizeof(stillALive), 0);

            if (stillALive == 0 || bytesRecv3<=0)
            {
                // if ejected then quit
                return 0;
            }

            // Receive this to Check for the winning conditions

            int bytesRecv4 = recv(sock, (void *)&cntMafia, sizeof(cntMafia), 0);
            int bytesRecv5 = recv(sock, (void *)&cntNonMafia, sizeof(cntNonMafia), 0);

            if (bytesRecv4 <= 0 || bytesRecv5 <= 0)
            {
                cout << "Some Error occured" << endl;
                return 1;
            }
            if (cntMafia == 0)
            {
                cout << "**************Players you have won the game**************" << endl;
                break;
            }

            if (cntMafia == cntNonMafia)
            {
                cout << "****************Mafia's have won the game**************" << endl;
                break;
            }
            // if still alive then go to the next round
        }
        else
        {
            //  if killed by mafia then quit
            return 0;
            
        }
    }

    close(sock);
    return 0;
}
