# Inter-Process Communication (IPC): UNIX Domain Sockets (`AF_UNIX` / `AF_LOCAL`)

> **In one line:** Socket API for **local, bidirectional** IPC using a filesystem path instead of IP:port; supports stream and datagram modes and can pass **file descriptors** between processes.

## Quick Revision

| Item | Remember |
| :--- | :--- |
| Server | `socket()` → `bind(path)` → `listen()` → `accept()` |
| Client | `socket()` → `connect(path)` |
| Address | `struct sockaddr_un` with `sun_path` |
| `SOCK_STREAM` | Connection, byte stream (like TCP) |
| `SOCK_DGRAM` | Datagrams, boundaries kept (like UDP, but reliable locally) |
| Duplex | Full duplex |
| Special feature | Pass FDs with `sendmsg()` + `SCM_RIGHTS` |
| Security | Filesystem permissions on the socket file |
| Cleanup | `unlink(path)` before `bind()` and on exit |
| QNX | Provided by the network stack (`io-pkt` / `io-sock`) |

UNIX Domain Sockets provide full-duplex, bidirectional communication between processes on the same machine. Unlike network sockets (`AF_INET`), UNIX domain sockets skip IP routing, checksums and packet encapsulation. On QNX, they are implemented by the network stack process (`io-pkt` or `io-sock`), which must be running.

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

* **Key Feature:** UNIX domain sockets allow passing **open file descriptors** (`SCM_RIGHTS`) and, on many systems, **process credentials** between processes using control messages (`cmsghdr`).

---

## Key Architectural Characteristics

* **Full-Duplex Communication:** Bi-directional data transfer using a single socket connection handle.
* **Buffered Transfer:** Higher throughput and lower latency than TCP/UDP loopback because protocol headers and routing are skipped.
* **Access Control:** Filesystem permissions (`0666`, `0600`) placed on the socket node regulate which user accounts can connect.
* **Descriptor Passing:** A server process can open a hardware device or file and transfer the active file descriptor directly to an unprivileged client process.

---

## Key Application Scenarios

* **Local Client-Server Daemons:** Connecting user applications to system daemons (e.g., Docker daemon, system logging services).
* **Descriptor Passing Architectures:** Privilege separation models where a privileged parent process opens restricted resources and passes descriptors to sandboxed child tasks.
* **Bidirectional Control & Status Interfaces:** Systems needing continuous, interactive two-way data streams with discrete socket options.

---

## Common Mistakes / Gotchas

* **`bind()` fails with `EADDRINUSE`** – the socket file from a previous run still exists. `unlink()` it first.
* **Stream sockets have no boundaries** – one `send()` can arrive in several `recv()` calls. Frame your data.
* **`sun_path` length limit** (around 100 bytes) – keep paths short.
* **Unhandled `SIGPIPE`** when the peer closes – use `MSG_NOSIGNAL` where available or ignore `SIGPIPE`.
* On QNX, `socket(AF_UNIX, ...)` fails if the network stack is not running.

---

## Interview Questions

<details>
<summary><b>Q1. UNIX socket vs. TCP socket on localhost?</b></summary>

Same API, but UNIX sockets use a file path, skip the IP stack (faster), use filesystem permissions for access control, and can pass file descriptors.
</details>

<details>
<summary><b>Q2. UNIX socket vs. pipe?</b></summary>

Sockets are bidirectional, support many clients through `accept()`, and offer datagram mode. Pipes are one-way and simpler.
</details>

<details>
<summary><b>Q3. How do you pass a file descriptor to another process?</b></summary>

Use `sendmsg()` with a control message of type `SCM_RIGHTS` containing the FD. The receiver gets a new FD pointing to the same open file via `recvmsg()`.
</details>

<details>
<summary><b>Q4. When would you use UNIX sockets on QNX instead of native messages?</b></summary>

For portable code shared with Linux, for libraries/frameworks that expect sockets, or when FD passing is needed. For deterministic local IPC, native messages are faster and give priority inheritance.
</details>

---

## Remember

**Local sockets with a path. Bidirectional. FD passing. Unlink the path before bind.**

---

## Code References

* [UNIX Socket Server (`unix_server.c`)](../../src/IPC/06_unix_sockets/unix_server.c)
* [UNIX Socket Client (`unix_client.c`)](../../src/IPC/06_unix_sockets/unix_client.c)