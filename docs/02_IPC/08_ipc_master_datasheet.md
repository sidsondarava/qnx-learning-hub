# QNX Microkernel IPC Architecture: Master Data Sheet

QNX Neutrino is built around a true microkernel architecture (`procnto`). Inter-Process Communication (IPC) is not merely an added feature; it forms the core backbone of the entire operating system—including system calls, driver interfaces, resource managers, and distributed networking.


---

## Complete QNX IPC Comparative Matrix

| IPC Mechanism | Primary Use Case | Blocking / Synchronization | Kernel Overhead & Transfer Speed | Storage / Namespace Handle | Max Payload Capacity |
| --- | --- | --- | --- | --- | --- |
| **Native Messaging** | Synchronous Client-Server transactions; Resource Managers. | Synchronous (Client SEND/REPLY-blocked; Server RECEIVE-blocked). | **Zero-Copy** direct user-space thread memory transfer via `procnto`. | Channel ID (`chid`) & Connection ID (`coid`). | Arbitrary buffer size (defined by process memory). |
| **Pulses** | Hardware Interrupt servicing, Timer events, and Non-blocking event triggers. | Asynchronous & Non-blocking for Sender. Receiver blocks on `MsgReceive()`. | Lightweight kernel queue insertion. High speed. | Attached Connection ID (`coid`). | Fixed **40-bits** (8-bit code + 32-bit value payload). |
| **Shared Memory** | High-throughput streaming (Video, Audio, Large Datasets). | Unsynchronized by default. Requires POSIX Mutex/Semaphore. | **Zero Kernel Overhead** post-setup (Direct RAM Bus access). | `/dev/shmem/name` | Virtual memory page limits (4 KB page-aligned). |
| **POSIX Message Queues** | Priority-sorted asynchronous event streams; Decoupled tasks. | Asynchronous Sender (blocks only when queue buffer is full). | Moderate (Kernel ring-buffer copy). | Named special path (`/qnx_mq` or `/dev/mqueue/`). | Configured via `mq_maxmsg` and `mq_msgsize`. |
| **Pipes & FIFOs** | Stream-based unstructured data pipelines; CLI redirection. | Synchronous / Blocking byte-stream by default. | Moderate (Kernel ring-buffer copy). | Anonymous descriptors or special FIFO node (`/tmp/name`). | Unstructured stream (Atomic up to `PIPE_BUF` = 4 KB). |
| **UNIX Domain Sockets** | Bidirectional Full-Duplex local daemons; Descriptor passing. | Synchronous / Blocking byte-stream or datagram by default. | Moderate (Kernel socket-buffer copy; Bypasses IP stack). | Filesystem socket node (`/tmp/name.sock`). | Stream buffer limit (Configured via `SO_SNDBUF` / `SO_RCVBUF`). |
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