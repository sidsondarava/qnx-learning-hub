# Inter-Process Communication (IPC): Native Messages

> **In one line:** Client `MsgSend()` → server `MsgReceive()` → server `MsgReply()`. Synchronous, the kernel copies data **directly** between the two processes, and the server runs at the **client's priority**.

## Quick Revision

| Item | Remember |
| :--- | :--- |
| Type | Synchronous, blocking, client-server |
| Server setup | `ChannelCreate()` → `chid` (or `name_attach()`) |
| Client setup | `ConnectAttach()` → `coid` (or `name_open()`) |
| Client states | `SEND-blocked` → `REPLY-blocked` → `READY` |
| Server state | `RECEIVE-blocked` while waiting in `MsgReceive()` |
| `rcvid` | `> 0` message, `== 0` pulse, `-1` error |
| Data copy | One direct copy, no intermediate kernel buffer |
| Priority | Server thread inherits client priority |
| Used by | Every POSIX call (`open`, `read`, `write`) to a resource manager |

QNX Native Messaging is a synchronous, blocking IPC primitive. The microkernel (`procnto`) copies data directly from the sender's buffer into the receiver's buffer, so there is no intermediate kernel buffer.

---

## Core Synchronous Workflow & APIs

```text
CLIENT THREAD                                   SERVER THREAD
--------------                                  ---------------
      |                                                |
      |--- 1. MsgSend() ------------------------------>| (Wakes if RECEIVE-blocked)
      |    (Enters SEND-blocked)                       |
      |                                                |--- 2. MsgReceive() -> rcvid
      |                                                |    (Processes request...)
      |                                                |
      |                                                |--- 3. MsgReply()
      |<-- Direct copy into client buffer -------------|
      |    (Client unblocked -> READY)                 |
      v                                                v

```

### 1. `MsgSend(coid, smsg, sbytes, rmsg, rbytes)`

* **Role:** Issued by the Client to transmit a request over a Connection ID (`coid`).
* **Thread State Transitions:**
* Transitions client to **SEND-blocked** if the server hasn't called `MsgReceive()`.
* Transitions client to **REPLY-blocked** once the server receives the payload, remaining blocked until `MsgReply()` is called.



### 2. `MsgReceive(chid, msg, bytes, info)`

* **Role:** Issued by the Server to accept incoming messages on a Channel ID (`chid`).
* **Thread State Transition:** Transitions server to **RECEIVE-blocked** if no messages are queued. Returns a unique Receive ID (`rcvid`) upon message arrival.

### 3. `MsgReply(rcvid, status, msg, bytes)`

* **Role:** Issued by the Server to send response data back to the client matching `rcvid`.
* **Kernel Action:** Copies data directly from server memory to client memory and transitions client from **REPLY-blocked** back to **READY**.

---

## Advanced Messaging APIs

### `MsgRead(rcvid, msg, bytes, offset)`

* Reads data from the client's memory buffer into the server's buffer without changing the client's state. Useful for inspecting headers before reading a full payload.

### `MsgWrite(rcvid, msg, bytes, offset)`

* Writes data directly into the client's memory buffer from the server before executing `MsgReply()`.

### `MsgError(rcvid, error)`

* Unblocks the client and sets its `errno` without sending a reply data payload.

---

## Key Architectural Characteristics

* **Synchronous & Blocking:** Integrates data transfer with execution control, eliminating the need for separate mutexes or semaphores.
* **Direct Data Transfer (Single Copy):** Microkernel copies data directly between client and server user-space memory buffers. No intermediate kernel buffers are allocated (sometimes loosely called "zero-copy").
* **Channel & Connection Abstraction:** Servers establish channels via `ChannelCreate()`; clients attach connections via `ConnectAttach()`.
* **Priority Inheritance:** Server thread temporarily inherits the client thread's execution priority upon receiving a message, preventing priority inversion.

---

## Key Application Scenarios

* **Synchronous Request-Response:** Deterministic client-server transactions.
* **Resource Manager & OS Gateways:** Powers standard POSIX I/O functions (`open`, `read`, `write`, `devctl`), which internally wrap vector messaging calls.
* **Partial Data Slicing (`MsgRead` / `MsgWrite`):** Enables servers to process large memory payloads directly from client memory chunks without needing large server buffers.

---

## Common Mistakes / Gotchas

* **Never replying** to a client leaves it REPLY-blocked forever. Every `MsgReceive()` must end with `MsgReply()` or `MsgError()`.
* **Treating `rcvid == 0` as a message** – it is a pulse; do not reply to it.
* **Deadlock:** two processes that `MsgSend()` to each other block forever. Rule: messages flow **one direction** (send "up" the hierarchy), use pulses to notify "down".
* **Hard-coding `pid`/`chid`** – use `name_attach()` / `name_open()` or a resource manager path instead.

---

## Interview Questions

<details>
<summary><b>Q1. Explain the MsgSend / MsgReceive / MsgReply flow and thread states.</b></summary>

Server waits in `MsgReceive()` (RECEIVE-blocked). Client calls `MsgSend()`: SEND-blocked until the server receives, then REPLY-blocked until `MsgReply()`. After the reply, the client becomes READY.
</details>

<details>
<summary><b>Q2. Why is QNX messaging synchronous? Isn't that slow?</b></summary>

Synchronous messaging combines data transfer and synchronization, needs no kernel queues or buffers, and gives natural flow control. The kernel copies directly between address spaces and often switches straight to the server, so it is very fast and deterministic.
</details>

<details>
<summary><b>Q3. What is the difference between a channel and a connection?</b></summary>

A channel (`chid`) is created by the server to receive messages. A connection (`coid`) is created by a client and attached to a channel; the client sends through it. Many connections can attach to one channel.
</details>

<details>
<summary><b>Q4. How does priority inheritance work with messages?</b></summary>

When a server thread receives a message, it runs at the client's priority. A high-priority client is served at high priority, and a low-priority client cannot steal time from higher-priority work.
</details>

<details>
<summary><b>Q5. How do you avoid deadlock with send-blocking messages?</b></summary>

Design a send hierarchy: clients send to servers, servers never send back to their clients. Servers notify clients asynchronously with pulses.
</details>

<details>
<summary><b>Q6. What are MsgRead() and MsgWrite() for?</b></summary>

They let the server read or write parts of the client's buffer at an offset without replying, e.g., read a header first and then the large payload directly into its final location.
</details>

---

## Remember

**Send → Receive → Reply. Always reply. Server runs at client priority. Send only "up", pulse "down".**

---

## Code References

* [Server Implementation (`server.c`)](../../src/IPC/01_native_messages/server.c)
* [Client Implementation (`client.c`)](../../src/IPC/01_native_messages/client.c)