# Inter-Process Communication (IPC): Native Messages

QNX Native Messaging is a synchronous, blocking, zero-copy IPC primitive. It establishes a direct Client-Server communication pipeline managed by the microkernel (`procnto`).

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
      |<-- Zero-Copy write to client buffer -----------|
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
* **Direct Data Transfer (Zero-Copy):** Microkernel copies data directly between client and server user-space memory buffers. No intermediate kernel buffers are allocated.
* **Channel & Connection Abstraction:** Servers establish channels via `ChannelCreate()`; clients attach connections via `ConnectAttach()`.
* **Priority Inheritance:** Server thread temporarily inherits the client thread's execution priority upon receiving a message, preventing priority inversion.

---

## Key Application Scenarios

* **Synchronous Request-Response:** Deterministic client-server transactions.
* **Resource Manager & OS Gateways:** Powers standard POSIX I/O functions (`open`, `read`, `write`, `devctl`), which internally wrap vector messaging calls.
* **Partial Data Slicing (`MsgRead` / `MsgWrite`):** Enables servers to process large memory payloads directly from client memory chunks without needing large server buffers.

---

## Code References

* [Server Implementation (`server.c`)](https://github.com/sidsondarava/qnx-learning-hub/blob/main/src/IPC/01_native_messages/Server.c)
* [Client Implementation (`client.c`)](https://github.com/sidsondarava/qnx-learning-hub/blob/main/src/IPC/01_native_messages/client.c)

```

***