// client server on different hosts
#include <bits/stdc++.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <stdlib.h>
#include <time.h>
using namespace std;

// Do something if Equal Votes something which can be included

int recv_fd(int socket_from_main)
{
    struct msghdr msg = {0};
    char buf[CMSG_SPACE(sizeof(int))];
    struct iovec io = {.iov_base = buf, .iov_len = sizeof(buf)};

    msg.msg_iov = &io;
    msg.msg_iovlen = 1;
    msg.msg_control = buf;
    msg.msg_controllen = sizeof(buf);

    if (recvmsg(socket_from_main, &msg, 0) < 0)
    {
        perror("recv_fd failed");
        return -1;
    }

    struct cmsghdr *cmsg = CMSG_FIRSTHDR(&msg);
    return *((int *)CMSG_DATA(cmsg)); // The Kernel gives us a NEW FD number here
}

int main(int argc, char *argv[])
{
    // set the seed for the random function its like a starting point in a book of infinite numbers
    srand(time(NULL));

    // fd of socket pair
    int socketPair_fd = stoi(argv[1]);

    // player count
    int player_count = stoi(argv[3]);

    // number of players joined and their fd
    vector<int> players_fd = {stoi(argv[2])};

    int roomId = socketPair_fd;
    send(players_fd[0], (void *)&roomId, sizeof(roomId), 0);

    // keep going until all the players have joined and if joining then pushback in players_fd else its a message so send to everyone
    while (players_fd.size() != player_count)
    {
        fd_set clipBoard;
        FD_ZERO(&clipBoard); // Wipe the clipboard clean

        // store every fd in the clipBoard while maintaining the max of these
        FD_SET(socketPair_fd, &clipBoard);
        int max_fd = socketPair_fd;

        for (auto &i : players_fd)
        {
            FD_SET(i, &clipBoard);
            // maintain the max_fd
            max_fd = max(max_fd, i);
        }

        // wait for someone to send
        select(max_fd + 1, &clipBoard, NULL, NULL, NULL);

        // check who sent
        if (FD_ISSET(socketPair_fd, &clipBoard))
        {
            int new_Client = recv_fd(socketPair_fd);

            players_fd.push_back(new_Client);
        }

        // send the message received to everyone
        for (auto &fd : players_fd)
        {
            char buffer[5000];
            if (FD_ISSET(fd, &clipBoard))
            {
                int bytesRecv = recv(fd, buffer, sizeof(buffer) - 1, 0);

                if (bytesRecv <= 0)
                {
                    continue;
                }

                buffer[bytesRecv] = '\0';

                for (auto &i : players_fd)
                {
                    if (i != fd)
                    {
                        send(i, buffer, bytesRecv, 0);
                    }
                }
            }
        }
    }

    // quit the intital thread
    string quit = "//00x2_QUIT";
    for (auto &fd : players_fd)
    {
        send(fd, quit.c_str(), strlen(quit.c_str()), 0);
    }

    // form the map of (names->sockets)
    unordered_map<string, int> m;
    // 2 people typing the same name so add /number at the end of each name so even if 2 same names nothing crashes
    int x = 1;

    // they will be sending their names so be ready to receive and put them in the map 'm'
    while (m.size() < player_count)
    {
        fd_set clipBoard;
        FD_ZERO(&clipBoard);

        int max_fd = 0;
        for (auto &i : players_fd)
        {
            FD_SET(i, &clipBoard);
            // maintain the max_fd
            max_fd = max(max_fd, i);
        }

        // wait for someone to send
        select(max_fd + 1, &clipBoard, NULL, NULL, NULL);

        for (auto &fd : players_fd)
        {
            char name[100];
            if (FD_ISSET(fd, &clipBoard))
            {
                int bytesRecv = recv(fd, name, sizeof(name) - 1, 0);

                if (bytesRecv <= 0)
                {
                    continue;
                }

                name[bytesRecv] = '\0';

                string namell = name;

                m[namell + "/" + to_string(x)] = fd;
                x++;
            }
        }
    }

    // assign the roles randomly

    /*
    Min 3  players are needed to play the game

    0-9   -> 1M, 1Det, 1Doc
    10-19 -> 2M, 2Det, 2Doc
    20-29 -> 3M, 3Det, 3Doc
    30-39 -> 4M, 4Det, 4Doc
    */

    // randomised sort to assign roles to everyone
    vector<pair<int, string>> v;

    for (auto &i : m)
    {
        v.push_back({rand(), i.first});
    }

    sort(v.begin(), v.end());

    int numOfRoles = (player_count / 10 + 1);

    unordered_map<string, string> Roles;

    // giving Roles to Mafia's
    for (int r = 0; r < numOfRoles; r++)
    {
        string role = "MAFIA";
        Roles[v[r].second] = "M";
        send(m[v[r].second], role.c_str(), strlen(role.c_str()), 0);
    }
    // giving Roles to Detective
    for (int r = numOfRoles; r < 2 * numOfRoles; r++)
    {
        string role = "DETECTIVE";
        Roles[v[r].second] = "Det";
        send(m[v[r].second], role.c_str(), strlen(role.c_str()), 0);
    }
    // giving Roles to Doctor
    for (int r = 2 * numOfRoles; r < 3 * numOfRoles; r++)
    {
        string role = "DOCTOR";
        Roles[v[r].second] = "Doc";
        send(m[v[r].second], role.c_str(), strlen(role.c_str()), 0);
    }
    // else all are villagers
    for (int r = 3 * numOfRoles; r < player_count; r++)
    {
        string role = "VILLAGER";
        Roles[v[r].second] = "Vil";
        send(m[v[r].second], role.c_str(), strlen(role.c_str()), 0);
    }

    // now start the game using 2 stages day and night
    // the game goes on until someone wins

    // to keep track of people who are alive or dead
    unordered_set<string> alive, dead;
    for (auto &i : m)
    {
        alive.insert(i.first);
    }

    while (true)
    {
        // these are to store the names of people who are killed by MAFIA and saved by DOC
        string KilledGuy = "", SavedGuy = "No One";

        /*
        at the night send all the names to the mafia's and ask them to vote whoever got voted the highest we will kill him
        */
        // this is so that the roles and the name list dont get concatenated due to TCP
        usleep(50000);
        string notMafia = "";
        for (auto &i : alive)
        {
            if (Roles[i] != "M")
            {
                notMafia += i + "\n";
            }
        }

        for (auto &i : alive)
        {
            if (Roles[i] == "M")
            {
                send(m[i], notMafia.c_str(), strlen(notMafia.c_str()), 0);
            }
        }

        // alive Mafia's talking to kill someone for 60 seconds
        auto start_time = chrono::steady_clock::now();
        int duration = 60;
        auto curr_time = chrono::steady_clock::now();
        while (curr_time - start_time < chrono::seconds(duration))
        {
            fd_set clipBoard;
            FD_ZERO(&clipBoard);

            int max_fd = 0;
            for (auto &i : alive)
            {
                if (Roles[i] == "M")
                {
                    FD_SET(m[i], &clipBoard);
                    // maintain the max_fd
                    max_fd = max(max_fd, m[i]);
                }
            }

            struct timeval timeout;
            timeout.tv_sec = 0;
            timeout.tv_usec = 100000; // select is also blocking so it will only be there for 100ms

            // wait for someone to send
            select(max_fd + 1, &clipBoard, NULL, NULL, &timeout);

            for (auto &i : alive)
            {
                if (Roles[i] == "M")
                {
                    char buffer[500];
                    if (FD_ISSET(m[i], &clipBoard))
                    {
                        int bytesRecv = recv(m[i], buffer, sizeof(buffer) - 1, 0);

                        if (bytesRecv <= 0)
                        {
                            continue;
                        }

                        buffer[bytesRecv] = '\0';

                        for (auto &j : alive)
                        {
                            if (Roles[j] == "M" && j != i)
                            {
                                send(m[j], buffer, bytesRecv, 0);
                            }
                        }
                    }
                }
            }

            curr_time = chrono::steady_clock::now();
        }

        // 60 seconds are over the voting time starts use the quit string above to quit those guys threads
        for (auto &i : alive)
        {
            if (Roles[i] == "M")
            {
                send(m[i], quit.c_str(), strlen(quit.c_str()), 0);
            }
        }

        // a map to store the votes
        unordered_map<string, int> votes;

        // receive the votes for the guy who was killed by MAFIA's
        for (auto &i : alive)
        {
            if (Roles[i] == "M")
            {
                char buffer[30];
                int bytesRecv = recv(m[i], buffer, sizeof(buffer) - 1, 0);

                if (bytesRecv <= 0)
                {
                    continue;
                }

                buffer[bytesRecv] = '\0';
                votes[buffer]++;
            }
        }

        // find the guy who got the maximum votes
        string killed = "";
        int v_cnt = 0;
        for (auto &i : votes)
        {
            if (i.second > v_cnt)
            {
                v_cnt = i.second;
                killed = i.first;
            }
        }

        // move him from alive to dead
        alive.erase(killed);
        dead.insert(killed);
        // storing the killed guy
        KilledGuy = killed;

        // we gotta make the doc and det break their loops as if MAFIA killed det or doc then straight up reach day
        for (auto &i : alive)
        {
            int al = 1;
            if (Roles[i] == "Doc" || Roles[i] == "Det")
                send(m[i], (void *)&al, sizeof(al), 0);
        }

        if (Roles[KilledGuy] == "Det" || Roles[KilledGuy] == "Doc")
        {
            int al = 0;
            send(m[KilledGuy], (void *)&al, sizeof(al), 0);
        }


        // the doctors wake Up
        int cntDoc = 0;
        for (auto &i : alive)
        {
            if (Roles[i] == "Doc")
            {
                cntDoc++;
            }
        }

        if (cntDoc != 0)
        {
            // if some doctors still alive give them the name list so they can vote
            string alive_Players = "";
            for (auto &i : alive)
            {
                if (Roles[i] != "Doc")
                {
                    alive_Players += i + '\n';
                }
            }

            alive_Players += killed;
            for (auto &i : alive)
            {
                if (Roles[i] == "Doc")
                {
                    send(m[i], alive_Players.c_str(), strlen(alive_Players.c_str()), 0);
                }
            }

            // a map to store the votes
            unordered_map<string, int> votes;

            for (auto &i : alive)
            {
                if (Roles[i] == "Doc")
                {
                    char buffer[30];
                    int bytesRecv = recv(m[i], buffer, sizeof(buffer) - 1, 0);

                    if (bytesRecv <= 0)
                    {
                        continue;
                    }

                    buffer[bytesRecv] = '\0';
                    votes[buffer]++;
                }
            }

            // find the guy who got the maximum votes
            string saved = "";
            int v_cnt = 0;
            for (auto &i : votes)
            {
                if (i.second > v_cnt)
                {
                    v_cnt = i.second;
                    saved = i.first;
                }
            }

            // storing the guy who was saved
            SavedGuy = saved;

            // save the guy now if he is dead
            if (dead.find(saved) != dead.end())
            {
                alive.insert(saved);
                dead.erase(saved);
            }
        }

        // detectives wake up

        int cntDet = 0;
        for (auto &i : alive)
        {
            if (Roles[i] == "Det")
            {
                cntDet++;
            }
        }

        if (cntDet != 0)
        {
            // if atleast 1 detective alive then send him the list of names so they can ask for the reveal of the name
            string alive_Players = "";
            for (auto &i : alive)
            {
                if (Roles[i] != "Det")
                {
                    alive_Players += i + '\n';
                }
            }

            // cant tell the detective initially that some guy was killed so this is done to include the name of the dead person also
            if (KilledGuy != SavedGuy)
            {
                alive_Players += KilledGuy;
            }

            for (auto &i : alive)
            {
                if (Roles[i] == "Det")
                {
                    send(m[i], alive_Players.c_str(), strlen(alive_Players.c_str()), 0);
                }
            }

            // a map to store the votes
            unordered_map<string, int> votes;

            for (auto &i : alive)
            {
                if (Roles[i] == "Det")
                {
                    char buffer[30];
                    int bytesRecv = recv(m[i], buffer, sizeof(buffer) - 1, 0);

                    if (bytesRecv <= 0)
                    {
                        continue;
                    }

                    buffer[bytesRecv] = '\0';
                    votes[buffer]++;
                }
            }

            // find the guy who got the maximum votes
            string check = "";
            int v_cnt = 0;
            for (auto &i : votes)
            {
                if (i.second > v_cnt)
                {
                    v_cnt = i.second;
                    check = i.first;
                }
            }

            // send the role of the guy
            string namecheck = check + " is a : " + Roles[check];
            for (auto &i : alive)
            {
                if (Roles[i] == "Det")
                {
                    send(m[i], namecheck.c_str(), strlen(namecheck.c_str()), 0);
                }
            }
        }

        // Day phase starts unlock chat for all and then take their votes
        // send them who was killed and saved by the doc
        string toBeSent = "This guy was killed by Mafia's : " + KilledGuy + "\n" + "This guy was Saved by Doctor : " + SavedGuy+'\n';
        for (auto &i : alive)
        {
            send(m[i], toBeSent.c_str(), strlen(toBeSent.c_str()), 0);
        }
        if (KilledGuy != SavedGuy)
        {
            send(m[KilledGuy], toBeSent.c_str(), strlen(toBeSent.c_str()), 0);
        }

        // since we are sending 2 messages one after another they might get concatenated due to TCP 
        usleep(5000);

        // send message to everyone if you are dead or alive
        if (KilledGuy != SavedGuy)
        {
            int a = 0;
            send(m[KilledGuy], (void *)&a, sizeof(a), 0);
        }

        for (auto &i : alive)
        {
            int a = 1;
            send(m[i], (void *)&a, sizeof(a), 0);
        }

        // start the chatting phase for 5 minutes
        auto start_time_c = chrono::steady_clock::now();
        int duration_c = 60;
        auto curr_time_c = chrono::steady_clock::now();
        while (curr_time_c - start_time_c < chrono::seconds(duration_c))
        {
            fd_set clipBoard;
            FD_ZERO(&clipBoard);

            int max_fd = 0;
            for (auto &i : alive)
            {
                FD_SET(m[i], &clipBoard);
                // maintain the max_fd
                max_fd = max(max_fd, m[i]);
            }

            struct timeval timeout;
            timeout.tv_sec = 0;
            timeout.tv_usec = 100000; // select is also blocking so it will only be there for 100ms

            // wait for someone to send
            select(max_fd + 1, &clipBoard, NULL, NULL, &timeout);

            for (auto &i : alive)
            {
                char buffer[500];
                if (FD_ISSET(m[i], &clipBoard))
                {
                    int bytesRecv = recv(m[i], buffer, sizeof(buffer) - 1, 0);

                    if (bytesRecv <= 0)
                    {
                        continue;
                    }

                    buffer[bytesRecv] = '\0';

                    for (auto &j : alive)
                    {
                        if (j != i)
                        {
                            send(m[j], buffer, bytesRecv, 0);
                        }
                    }
                }
            }

            curr_time_c = chrono::steady_clock::now();
        }

        // 5min are over the voting time starts use the quit string above to quit those guys threads
        for (auto &i : alive)
        {
            send(m[i], quit.c_str(), strlen(quit.c_str()), 0);
        }

        // because these 2 messages cant be merged together so we do this
        usleep(5000);

        // send the names of the players to all of them for voting purpose
        string alive_Players = "";
        for (auto &i : alive)
        {
            alive_Players += i + '\n';
        }

        for (auto &i : alive)
        {
            send(m[i], alive_Players.c_str(), strlen(alive_Players.c_str()), 0);
        }

        // a map to store the votes
        unordered_map<string, int> votes_e;

        for (auto &i : alive)
        {
            char buffer[30];
            int bytesRecv = recv(m[i], buffer, sizeof(buffer) - 1, 0);

            if (bytesRecv <= 0)
            {
                continue;
            }

            buffer[bytesRecv] = '\0';
            string x = buffer;
            votes_e[x]++;
        }

        // find the guy who got the maximum votes
        string eject = "";
        int v_cnt_e = 0;
        for (auto &i : votes_e)
        {
            if (i.second > v_cnt_e)
            {
                v_cnt_e = i.second;
                eject = i.first;
            }
        }

        string ejection = "The guy who was voted Out was : " + eject;

        for (auto &i : alive)
        {
            send(m[i], ejection.c_str(), strlen(ejection.c_str()), 0);
        }

        alive.erase(eject);
        dead.insert(eject);

        // once again put the guy who was ejected out of the game
        // send message to everyone if you are dead or alive
        usleep(5000);

        for (auto &i : alive)
        {
            int a = 1;
            send(m[i], (void *)&a, sizeof(a), 0);
        }
        int a = 0;
        send(m[eject], (void *)&a, sizeof(a), 0);

        // new game starts another nights
        int cntMafia = 0;
        int cntNonMafia = 0;

        for (auto &i : alive)
        {
            if (Roles[i] == "M")
            {
                cntMafia++;
            }
            else
            {
                cntNonMafia++;
            }
        }

        // due to TCP
        usleep(5000);

        for (auto &i : alive)
        {
            send(m[i], (void *)&cntMafia, sizeof(cntMafia), 0);
        }

        usleep(50000);

        for (auto &i : alive)
        {
            send(m[i], (void *)&cntNonMafia, sizeof(cntNonMafia), 0);
        }

        if (cntMafia == 0)
        {
            break;
        }

        if (cntMafia == cntNonMafia)
        {
            break;
        }
    }

    // **************************close every socket***************************************
    close(socketPair_fd);
    for (auto &i : players_fd)
    {
        close(i);
    }
    return 0;
}
