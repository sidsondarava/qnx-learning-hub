
---

# Inter-Process Communication (IPC): Remote Procedure Call (RPC)

## What Part

A **Remote Procedure Call (RPC)** is an inter-process and inter-node communication abstraction. It allows an application to invoke a procedure or method located in a different process memory space (or on a physically distinct machine across a network) using the exact same syntactic call convention as a local function call.

```
+-------------+                     +-------------+
|   Client    |                     |   Server    |
| Application |                     | Application |
+------+------+                     +------+------+
       |  local call                       ^  dispatches
       v                                   |
+-------------+                     +-------------+
| Client Stub |                     | Server Stub |
+------+------+                     +------+------+
       |  serialize (marshal)              ^  deserialize (unmarshal)
       v                                   |
+-------------+                     +-------------+
|   Network   | ===== Wire (TCP) =====> |   Network   |
| (Sockets)   | <==== Connection ===== | (Sockets)   |
+-------------+                     +-------------+

```

---

## Why It's Needed

* **Location Transparency:** Decouples procedural logic from network routing, interface addressing, and transport management.
* **Separation of Concerns:** Application developers implement business or control logic without manually formatting bytes or managing connection state machines in every module.
* **Distributed Microservices & IPC:** Essential for complex software systems (automotive ECUs, robotics, distributed backends) where tasks run in isolated address spaces for safety, fault isolation, and concurrency.
* **Language & System Interoperability:** Standardizes data serialization schemas, allowing a C++ service to talk seamlessly to services in C, Rust, or Python.

---

## Key Concepts

* **Interface Definition Language (IDL):** A specification file (e.g., Protobuf `.proto`, CommonAPI FIDL) defining functions, inputs, and outputs independently of the host language.
* **Stubs (Proxy & Skeleton):**
* **Client Stub (Proxy):** Implements the local interface, gathers arguments, serializes them, sends the payload, and waits for the return value.
* **Server Stub (Skeleton/Dispatcher):** Unpacks incoming wire payloads, resolves function lookup tables, executes the concrete implementation, and serializes the return payload back.


* **Marshalling & Unmarshalling:** Packing structured in-memory data (structs, primitives, dynamic arrays) into a flat byte stream, and re-constructing that data on the opposite side (addressing endianness, alignment, and padding).
* **Wire Protocol & Frame Envelope:** Framing bytes to establish boundaries over stream protocols (like TCP) using headers containing `payload_length`, `message_id`, and `function_id`.

---

## How It Works on QNX / Linux Systems

| Mechanism | Linux Architecture | QNX Neutrino RTOS |
| --- | --- | --- |
| **Underlying IPC Abstraction** | Berkeley Sockets (`sys/socket.h`), Unix Domain Sockets (`AF_UNIX`), Shared Memory (`shm_open`), or D-Bus / gRPC. | Native Microkernel Message Passing (`MsgSend()`, `MsgReceive()`, `MsgReply()`), Resource Managers (`resmgr_attach()`), or standard POSIX Sockets. |
| **QNX Native Equivalent** | Linux lacks a single native RPC primitive in the kernel; developers rely on POSIX sockets, pipelines, or user-space frameworks. | In QNX, **every POSIX call is inherently an RPC**. The C standard library wraps `open()`, `read()`, and `write()` into `MsgSendv()` packets delivered to kernel channels handled by driver processes. |
| **Transport Selection** | Use POSIX domain sockets (`AF_UNIX`) for same-board IPC; use standard TCP/UDP (`AF_INET`) for board-to-board/ECU communication. | Use native channels (`ChannelCreate()`) for zero-copy/microkernel-bounded local IPC; use standard BSD POSIX Sockets for TCP/IP network RPC. |
| **Real-Time Determinism** | Requires `SCHED_FIFO` / `SCHED_RR`, socket buffer tuning (`SO_RCVBUF`), and `epoll` non-blocking event loops. | Native priority inheritance is preserved across `MsgSend()` boundaries. For standard POSIX TCP sockets, assign proper thread priorities (`pthread_setschedparam`). |

---

## Code References
* [rpc_protocol (`rpc_protocol.h`)](../../src/IPC/07_rpc/rpc_protocol.h)
* [rpc_server (`rpc_server.c`)](../../src/IPC/07_rpc/rpc_server.cpp)
* [Srpc_client (`rpc_client.c`)](../../src/IPC/07_rpc/rpc_client.cpp)
