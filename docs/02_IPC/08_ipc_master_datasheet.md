# QNX Microkernel IPC Architecture: Master Data Sheet

QNX Neutrino is built around a true microkernel architecture (`procnto`). Inter-Process Communication (IPC) is not merely an added feature; it forms the core backbone of the entire operating system—including system calls, driver interfaces, resource managers, and distributed networking.

## 1-Minute Revision

| IPC | One-liner | Sync? | Boundaries? | Best For |
| :--- | :--- | :--- | :--- | :--- |
| **Native Message** | Send → Receive → Reply | Sync | Yes | Commands, request/response, drivers |
| **Pulse** | 40-bit async notification | Async | Yes | Interrupts, timers, "data ready" |
| **Shared Memory** | Same RAM in two processes | None (DIY) | N/A | Large/high-rate data |
| **Message Queue** | Priority mailbox | Async | Yes | Decoupled, prioritized events |
| **Pipe / FIFO** | One-way byte stream | Blocking | No | Simple streams, shell pipelines |
| **UNIX Socket** | Local bidirectional socket | Blocking | Stream: No / Dgram: Yes | Portable daemons, FD passing |
| **RPC** | Remote call looks local | Usually sync | Yes | Typed service APIs, distributed |

**Fastest → slowest (typical):** Shared memory → Pulses / Native messages → Message queues / Pipes / UNIX sockets → RPC over TCP.

**Kernel-native in QNX:** messages, pulses (in `procnto`). **Need a server process:** `mqueue` (queues), `pipe` (pipes/FIFOs), `io-pkt`/`io-sock` (sockets).


---

## Complete QNX IPC Comparative Matrix

| IPC Mechanism | Primary Use Case | Blocking / Synchronization | Kernel Overhead & Transfer Speed | Storage / Namespace Handle | Max Payload Capacity |
| --- | --- | --- | --- | --- | --- |
| **Native Messaging** | Synchronous Client-Server transactions; Resource Managers. | Synchronous (Client SEND/REPLY-blocked; Server RECEIVE-blocked). | **Single direct copy** between user-space buffers via `procnto` (no intermediate kernel buffer). | Channel ID (`chid`) & Connection ID (`coid`). | Arbitrary buffer size (defined by process memory). |
| **Pulses** | Hardware Interrupt servicing, Timer events, and Non-blocking event triggers. | Asynchronous & Non-blocking for Sender. Receiver blocks on `MsgReceive()`. | Lightweight kernel queue insertion. High speed. | Attached Connection ID (`coid`). | Fixed **40-bits** (8-bit code + 32-bit value payload). |
| **Shared Memory** | High-throughput streaming (Video, Audio, Large Datasets). | Unsynchronized by default. Requires POSIX Mutex/Semaphore. | **Zero Kernel Overhead** post-setup (Direct RAM Bus access). | `/dev/shmem/name` | Virtual memory page limits (4 KB page-aligned). |
| **POSIX Message Queues** | Priority-sorted asynchronous event streams; Decoupled tasks. | Asynchronous Sender (blocks only when queue buffer is full). | Moderate (message to `mqueue` server + buffer copy). | Named path under `/dev/mqueue/`. | Configured via `mq_maxmsg` and `mq_msgsize`. |
| **Pipes & FIFOs** | Stream-based unstructured data pipelines; CLI redirection. | Synchronous / Blocking byte-stream by default. | Moderate (message to `pipe` server + buffer copy). | Anonymous descriptors or special FIFO node (`/tmp/name`). | Unstructured stream (atomic up to `PIPE_BUF`). |
| **UNIX Domain Sockets** | Bidirectional Full-Duplex local daemons; Descriptor passing. | Synchronous / Blocking byte-stream or datagram by default. | Moderate (handled by `io-pkt`/`io-sock`; bypasses IP layer). | Filesystem socket node (`/tmp/name.sock`). | Stream buffer limit (Configured via `SO_SNDBUF` / `SO_RCVBUF`). |
| **RPC (Qnet / gRPC / SOME/IP)** | Typed, contract-based procedure calls across local processes or distributed nodes. | Typically synchronous (Client blocks waiting for proxy stub return); Async models use futures/callbacks. | Transport cost + **Serialization/Deserialization overhead** (Protobuf/JSON/FIDL). | Network path (`/net/node/dev/...`), IP Endpoint, or Unix Socket. | Constrained by IDL schema and underlying transport buffer limits. |

---

## Architectural Decision Tree: When to Use Which IPC

```text
                                  WHAT IS YOUR DATA / CONTROL REQUIREMENT?
                                                     |
       +---------------------------------------------+---------------------------------------------+
       |                                             |                                             |
[ HIGH BANDWIDTH / LARGE DATA ]             [ FAST SIGNALING / EVENTS ]               [ STRUCTURAL / SERVICE CALLS ]
       |                                             |                                             |
       v                                             v                                             v
  Shared Memory                                QNX Pulses                                       RPC
  (Paired with Mutex / Pulses)              (ISR-Safe, 40-bit Payload)                 (Contract-Based / IDL)
                                                                                           |
                                                                        +------------------+------------------+
                                                                        |                                     |
                                                               [ LOCAL PROCESS / QNET ]              [ DISTRIBUTED / IP ]
                                                                        |                                     |
                                                                        v                                     v
                                                             Direct Native Messaging                  gRPC / SOME/IP
                                                           (MsgSend / MsgReceive / MsgReply)       (Sockets / TCP / UDP)
       +---------------------------------------------+---------------------------------------------+
                                                     |
                                                     v
                                      [ NEED ASYNCHRONOUS DECOUPLING? ]
                                                     |
                        +----------------------------+----------------------------+
                        |                                                         |
             [ PRIORITY-BASED MESSAGES ]                               [ STREAM / SOCKETS ]
                        |                                                         |
                        v                                                         v
              POSIX Message Queues                                       Pipes / FIFOs / Sockets
          (mq_send / mq_receive)                                      (Full-Duplex / Unstructured)

```

---

## Interview Questions (Comparison Style)

<details>
<summary><b>Q1. Which IPC would you use to send a 4K camera frame at 30 fps between processes?</b></summary>

Shared memory (ring of frame buffers) for the data, plus a pulse or semaphore to signal "frame N ready". Copying 30 large frames per second via messages or pipes wastes CPU.
</details>

<details>
<summary><b>Q2. Which IPC for a driver API (configure, read status)?</b></summary>

A resource manager with native messages (`open`/`read`/`write`/`devctl`). Synchronous, priority inheritance, POSIX interface for clients.
</details>

<details>
<summary><b>Q3. How should an interrupt wake a user thread?</b></summary>

With a pulse (or other `sigevent`) delivered by the kernel via `InterruptAttachEvent()` or returned from the ISR.
</details>

<details>
<summary><b>Q4. Which IPC mechanisms keep message boundaries?</b></summary>

Native messages, pulses, message queues, datagram sockets. Pipes/FIFOs and stream sockets do not.
</details>

<details>
<summary><b>Q5. Which IPC mechanisms give priority inheritance?</b></summary>

Native messages (server runs at client priority) and pulses (carry a priority). Shared memory relies on the mutex you use (QNX mutexes have priority inheritance).
</details>

<details>
<summary><b>Q6. Why is QNX IPC so central compared to Linux?</b></summary>

In a microkernel, drivers, filesystems and the network stack are separate processes. Every `open()`/`read()`/`write()` is a message to one of them, so IPC is the OS's main "system call" path.
</details>

---

## Remember

**Control → messages. Events → pulses. Bulk data → shared memory. Portable/async → queues, pipes, sockets. Typed services → RPC.**