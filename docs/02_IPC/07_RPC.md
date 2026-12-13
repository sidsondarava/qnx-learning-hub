# Inter-Process Communication (IPC): Remote Procedure Call (RPC)

> **In one line:** RPC makes a call to another process/machine look like a local function call: a **client stub** serializes the arguments, a transport carries them, and a **server stub** deserializes, calls the real function and sends the result back.

## Quick Revision

| Item | Remember |
| :--- | :--- |
| Goal | Location transparency – remote call looks local |
| IDL | Interface definition (e.g., `.proto`, FIDL) used to generate stubs |
| Client stub (proxy) | Marshals args, sends, waits for result |
| Server stub (skeleton) | Unmarshals, dispatches by function ID, marshals result |
| Marshalling issues | Endianness, padding/alignment, variable-length data |
| Framing over TCP | Header with length + message ID + function ID |
| Examples | gRPC, SOME/IP (automotive), CommonAPI, D-Bus |
| QNX insight | Every POSIX call to a resource manager **is** an RPC over native messages |

## What Is It?

A **Remote Procedure Call (RPC)** is an inter-process and inter-node communication abstraction. It allows an application to invoke a procedure or method located in a different process memory space (or on a physically distinct machine across a network) using the exact same syntactic call convention as a local function call.

```text
+-------------+                         +-------------+
|   Client    |                         |   Server    |
| Application |                         | Application |
+------+------+                         +------+------+
       |  local call                           ^  dispatches
       v                                       |
+-------------+                         +-------------+
| Client Stub |                         | Server Stub |
+------+------+                         +------+------+
       |  serialize (marshal)                  ^  deserialize (unmarshal)
       v                                       |
+-------------+                         +-------------+
|  Transport  | ===== request  =======> |  Transport  |
|  (Sockets)  | <==== response ======== |  (Sockets)  |
+-------------+                         +-------------+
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

## Common Mistakes / Gotchas

* **Sending raw structs** over the wire: padding and endianness differ between compilers/CPUs. Serialize field by field in a fixed byte order.
* **Assuming one `recv()` = one message** on TCP. Read the header first, then exactly `payload_length` bytes.
* **No timeouts:** a dead server blocks the client forever. Add timeouts and error codes.
* **Ignoring partial failure:** a remote call can fail in ways a local call cannot (network loss, server restart). Design for retries and idempotency.

---

## Interview Questions

<details>
<summary><b>Q1. What is RPC and what problem does it solve?</b></summary>

It lets code call a function in another process or machine as if it were local, hiding transport, serialization and connection handling.
</details>

<details>
<summary><b>Q2. What are stubs?</b></summary>

Generated code on both sides. The client stub (proxy) packs arguments and sends them; the server stub (skeleton) unpacks them, calls the real function, and packs the result.
</details>

<details>
<summary><b>Q3. What is marshalling and why is it hard?</b></summary>

Converting in-memory data to a flat byte stream. Hard because of endianness, struct padding, pointers, and variable-length fields.
</details>

<details>
<summary><b>Q4. How is RPC related to QNX message passing?</b></summary>

QNX's `MsgSend()`/`MsgReply()` is a native synchronous RPC. libc turns `read()`/`write()` into messages sent to a resource manager, which "executes the procedure" and replies. With Qnet this even works across machines.
</details>

<details>
<summary><b>Q5. Which RPC frameworks are used in automotive?</b></summary>

SOME/IP (AUTOSAR, service-oriented over Ethernet), CommonAPI, and gRPC in some infotainment/cloud-connected stacks.
</details>

---

## Remember

**Stub → marshal → transport → unmarshal → call → reply. In QNX, every POSIX I/O call is already an RPC.**

---

## Code References

* [RPC protocol (`rpc_protocol.h`)](../../src/IPC/07_rpc/rpc_protocol.h)
* [RPC server (`rpc_server.cpp`)](../../src/IPC/07_rpc/rpc_server.cpp)
* [RPC client (`rpc_client.cpp`)](../../src/IPC/07_rpc/rpc_client.cpp)
