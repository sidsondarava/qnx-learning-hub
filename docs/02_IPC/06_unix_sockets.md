```markdown
# Inter-Process Communication (IPC): UNIX Domain Sockets (`AF_UNIX` / `AF_LOCAL`)

UNIX Domain Sockets provide full-duplex, bidirectional communication between processes on the same machine. Unlike network sockets (`AF_INET`), UNIX domain sockets route data entirely within kernel memory, bypassing network stack overheads like IP checksumming, routing, and packet encapsulation.

---

## Core Workflow & System Calls

```text
       SERVER PROCESS                                  CLIENT PROCESS
  ------------------------                        ------------------------
             |                                               |
  1. socket(AF_UNIX, SOCK_STREAM, 0)              1. socket(AF_UNIX, SOCK_STREAM, 0)
             |                                               |
  2. bind(server_fd, "/tmp/app.sock")                        |
             |                                               |
  3. listen(server_fd, backlog)                              |
             |                                               |
  4. accept(server_fd) <-------------------------- 2. connect(client_fd, "/tmp/app.sock")
     (Blocks until client connects)                          |
             |                                               |
             +======== Bidirectional Data Stream ============+
             |                                               |
  5. read() / write()                             3. write() / read()

```

### 1. `socket(AF_UNIX, int type, 0)`

* **Role:** Creates an endpoint for communication.
* **Socket Types:**
* `SOCK_STREAM`: Connection-oriented, byte-stream socket (like TCP).
* `SOCK_DGRAM`: Connectionless, message-boundary-preserving datagram socket (like UDP).



### 2. `bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen)`

* **Role:** Assigns a filesystem path (e.g., `/tmp/app.sock`) to the socket using `struct sockaddr_un`.

### 3. `listen(int sockfd, int backlog)` & `accept(...)`

* **Role:** Marks the socket as passive to accept incoming client connection requests and returns a new socket descriptor dedicated to that client.

### 4. Ancillary Data Transfer (`sendmsg` / `recvmsg`)

* **Key Feature:** UNIX domain sockets allow passing **open file descriptors** and **process credentials** (`struct ucred`) between processes using control messages (`cmsghdr`).

---

## Key Architectural Characteristics

* **Full-Duplex Communication:** Bi-directional data transfer using a single socket connection handle.
* **Kernel Memory Transfer:** High throughput and low latency compared to TCP/UDP sockets due to bypassed protocol headers and routing layers.
* **Access Control:** Filesystem permissions (`0666`, `0600`) placed on the socket node regulate which user accounts can connect.
* **Descriptor Passing:** A server process can open a hardware device or file and transfer the active file descriptor directly to an unprivileged client process.

---

## Key Application Scenarios

* **Local Client-Server Daemons:** Connecting user applications to system daemons (e.g., Docker daemon, system logging services).
* **Descriptor Passing Architectures:** Privilege separation models where a privileged parent process opens restricted resources and passes descriptors to sandboxed child tasks.
* **Bidirectional Control & Status Interfaces:** Systems needing continuous, interactive two-way data streams with discrete socket options.

---

## Code References

* [UNIX Socket Server (`unix_server.c`)](../../src/IPC/06_unix_sockets/unix_server.c)
* [UNIX Socket Client (`unix_client.c`)](../../src/IPC/06_unix_sockets/unix_client.c)