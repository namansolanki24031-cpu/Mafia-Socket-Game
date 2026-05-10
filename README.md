# 🔫 Mafia Socket Game

A multiplayer **Mafia** game that runs entirely over the network, built from scratch in **C++** using raw TCP/IP sockets, Unix socket pairs, multi-process architecture, and multithreading — no external libraries.

Built as a Networks course project.

---

## 🏗️ Architecture

```
                    ┌─────────────────┐
                    │   Main Server   │  ← Single public IP, Port 8080
                    │  (Main_Server)  │
                    └────────┬────────┘
                             │  fork() + execlp() per room
               ┌─────────────┼─────────────┐
               │             │             │
       ┌───────┴──────┐  ┌───┴──────┐  ┌──┴───────┐
       │ Child Server │  │  Child   │  │  Child   │
       │   (Room 1)   │  │ (Room 2) │  │ (Room N) │
       └──────┬───────┘  └────┬─────┘  └────┬─────┘
              │               │              │
          Players          Players        Players
```

- **Main Server** — accepts all incoming connections on a single public IP
- **Child Server** — one process per room, handles all gameplay
- **Socket Forwarding** — uses `socketpair()` + `SCM_RIGHTS` to forward player file descriptors from Main Server to Child Server (since Child has no public IP)
- **select()** — used in Child Server for non-blocking multiplexing of all player sockets
- **Multithreading** — used on the Player side for simultaneous send/recv during chat phases

---

## 🎮 How the Game Works

### Roles
| Role | Count | Ability |
|------|-------|---------|
| Mafia | 1 per 10 players | Kill a player each night |
| Doctor | 1 per 10 players | Save a player each night |
| Detective | 1 per 10 players | Reveal a player's role each night |
| Villager | Rest | Vote out suspects during the day |

### Game Loop
```
Night Phase
  ├── Mafia chat privately and vote to kill someone
  ├── Doctor votes to save someone
  └── Detective inspects someone's role

Day Phase
  ├── Everyone is told who was killed / saved
  ├── Open chat for all alive players (60 seconds)
  ├── Players vote to eject someone
  └── Check win condition

Repeat until:
  ✔ All Mafia are ejected  → Players win
  ✔ Mafia count == Non-Mafia count → Mafia wins
```

---

## ⚙️ Requirements

- Linux (Ubuntu recommended)
- `g++` with C++11 or later
- 3 separate terminal windows (or machines)

---

## 🚀 How to Run

### Step 1 — Compile all files

```bash
g++ -o Main_Server Main_Server.cpp
g++ -o Child_Server Child_Server.cpp
g++ -o Player Player.cpp -lpthread
```

### Step 2 — Find the server's IP address

On the machine that will run the Main Server, run:

```bash
ip a
# or
hostname -I
```

Note the IP address (e.g. `192.168.1.10`). You'll need it in the next step.

### Step 3 — Update the IP in Player.cpp

Open `Player.cpp` and find this line:

```cpp
inet_pton(AF_INET, "YOUR_SERVER_IP_HERE", &server_addr.sin_addr);
```

Replace `YOUR_SERVER_IP_HERE` with the actual IP of the machine running Main Server, then recompile:

```bash
g++ -o Player Player.cpp -lpthread
```

### Step 4 — Start the Main Server

On the server machine:

```bash
./Main_Server
```

You should see:
```
Server listening on IP : 0.0.0.0 and port : 8080
```

### Step 5 — Start Players

On each player machine (or separate terminals on the same machine):

```bash
./Player
```

**First player** — creates the room:
```
Do you want to create a Room (Yes or No) : Yes
How many players will play the Game : 4
The Room Id is : 5        ← share this ID with others
```

**Other players** — join the room:
```
Do you want to create a Room (Yes or No) : No
Give the Room Id you want to Join : 5
```

Once all players have joined, the game starts automatically.

---

## 📁 File Structure

```
.
├── Main_Server.cpp   # Accepts connections, forks child servers, forwards sockets
├── Child_Server.cpp  # Handles one game room — all game logic lives here
└── Player.cpp        # Client — connects to server and plays the game
```

---

## 🔧 Key Concepts Used

| Concept | Where |
|--------|-------|
| `socket()`, `bind()`, `listen()`, `accept()` | Main_Server.cpp |
| `socketpair()` + `SCM_RIGHTS` (FD forwarding) | Main_Server.cpp + Child_Server.cpp |
| `fork()` + `execlp()` | Main_Server.cpp |
| `select()` for I/O multiplexing | Child_Server.cpp |
| `std::thread` + `std::atomic` | Player.cpp |
| `chrono::steady_clock` for timers | Child_Server.cpp |

---

## ⚠️ Known Limitations

- Minimum **3 players** required to start a game
- Player names must be unique (server appends `/N` internally to handle duplicates)
- If a player disconnects mid-game, the server may hang on that socket
- Currently only tested on Linux — not compatible with Windows or macOS

---

## 👤 Author

**Naman** — Roll No. 2403123  
Networks Course Project
