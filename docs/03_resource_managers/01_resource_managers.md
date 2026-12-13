# Resource Managers (`iofunc_*`)

> **In one line:** A resource manager is a **user-space server** that registers a path (e.g., `/dev/mydev`); clients use normal `open`/`read`/`write`/`devctl`, libc turns them into **messages**, and the resource manager handles them.

## Quick Revision

| Item | Remember |
| :--- | :--- |
| What | User-space driver/server owning a pathname |
| Register path | `resmgr_attach()` |
| Default handlers | `iofunc_func_init()` fills connect + I/O function tables |
| Device object | `iofunc_attr_t` – **one per device** (permissions, size, times) |
| Client session | `iofunc_ocb_t` (OCB) – **one per `open()`** (offset, mode) |
| Main loop | `dispatch_block()` + `dispatch_handler()` |
| Message types | `_IO_CONNECT` (open), `_IO_READ`, `_IO_WRITE`, `_IO_DEVCTL`, `_IO_CLOSE` |
| Permission helpers | `iofunc_read_verify()`, `iofunc_write_verify()` |
| Reply styles | Fill `ctp` + return `_RESMGR_NPARTS()` / `_RESMGR_DEFAULT`, or `MsgReply()` + `_RESMGR_NOREPLY` |
| Why | Fault isolation, restartable drivers, POSIX interface, priority inheritance |

QNX Resource Managers are user-space processes that register a pathname prefix (such as `/dev/myresmgr`) with the microkernel (`procnto`). They act as proxy daemons, converting standard POSIX I/O calls (`open`, `read`, `write`, `devctl`, `close`) from client applications into underlying device actions via QNX Native Messages.

---

## Core Synchronous Workflow & Architectural Layering

```text
CLIENT APP (User Space)                           RESOURCE MANAGER PROCESS (User Space)
-----------------------                           ------------------------------------
           |                                                        |
 1. open("/dev/myresmgr", O_RDWR)                                  |
           |                                                        |
 2. write(fd, "payload", len)                                       |
           │ (libc converts write() into _IO_WRITE message)          |
           ▼                                                        |
    [ QNX Microkernel (procnto) ]                                   |
           │ (MsgSendv via Connection ID - coid)                    |
           ▼                                                        |
           +=======================================================>| 3. Unblocks dispatch_block()
                                                                    |
                                                                    | 4. iofunc_write_verify()
                                                                    |    (Checks client permissions)
                                                                    |
                                                                    | 5. Process & store payload
                                                                    |
                                                                    | 6. MsgReply() / _IO_SET_WRITE_NBYTES
           |<=======================================================|    (Unblocks client write())
           v                                                        v
 (Client unblocked -> READY)                              (Returns to dispatch_block())

```

### 1. `resmgr_attach(dpp, &resmgr_attr, "/path", ...)`

* **Role:** Registers a pathname prefix in `/dev/` with `procnto`.
* **Kernel Action:** Maps incoming message routes on that path to the Resource Manager's dispatch handle (`dpp`).

### 2. `iofunc_func_init(&connect_funcs, &io_funcs)`

* **Role:** Initializes the `resmgr_connect_funcs_t` and `resmgr_io_funcs_t` function pointer tables with default POSIX handlers (`iofunc_*`).

### 3. `iofunc_attr_init(&attr, mode, ...)`

* **Role:** Initializes the device attributes structure (`iofunc_attr_t`), defining permissions (`0666`), owner UID/GID, and object type (`S_IFCHR`).

### 4. `dispatch_block(ctp)` & `dispatch_handler(ctp)`

* **Role:** The primary event loop. Blocks on `MsgReceive()` waiting for client messages on the channel, then routes arriving payloads to the appropriate handler in `connect_funcs` or `io_funcs`.

---

## Key Core Data Structures

* **`iofunc_attr_t` (Device Attributes):** Represents the **device itself** in memory.
* **Scope:** 1 instance per registered device.
* **Contains:** Device permissions, owner ID, file size, access timestamps, and count of open client connections.


* **`iofunc_ocb_t` (Open Control Block):** Represents an **active client connection** to the device.
* **Scope:** 1 instance per `open()` call (multiple clients opening the same device get unique OCBs).
* **Contains:** Client-specific read/write offset (`ocb->offset`), open access modes (`O_RDONLY`, `O_WRONLY`, `O_RDWR`), and flags.



---

## Detailed Message Walkthrough

### 1. Path Connection (`open`)

1. Client calls `open("/dev/myresmgr", O_RDWR)`.
2. `procnto` matches `/dev/myresmgr` to the Resource Manager and returns a Connection ID (`coid`).
3. `libc` sends a `_IO_CONNECT` message.
4. ResMgr invokes `iofunc_open_default()`, verifies permissions against `iofunc_attr_t`, and allocates an `iofunc_ocb_t` for this client connection.

### 2. Data Read (`read`)

1. Client calls `read(fd, buffer, bytes)`.
2. `libc` packages request into a `_IO_READ` message containing `nbytes` and `offset`.
3. ResMgr executes `my_io_read()`.
4. Permissions are validated via `iofunc_read_verify()`.
5. Data is copied back to client memory using `MsgReply()`, and `ocb->offset` is updated.
6. Handler returns `_RESMGR_NOREPLY` because `MsgReply()` was explicitly called inside the function.

### 3. Data Write (`write`)

1. Client calls `write(fd, buffer, bytes)`.
2. `libc` packages request into a `_IO_WRITE` message with payload data attached.
3. ResMgr executes `my_io_write()`.
4. Permissions are validated via `iofunc_write_verify()`.
5. Data is extracted from `(msg + 1)` and stored in hardware or internal buffers.
6. Handler sets byte count using `_IO_SET_WRITE_NBYTES(ctp, nbytes)` and returns `_RESMGR_DEFAULT` to let the dispatch framework send the POSIX completion reply.

---

## Key Architectural Characteristics

* **Fault Isolation:** Drivers run as isolated user-space binaries. A crash or bad pointer inside a Resource Manager kills only that process; the QNX microkernel and other drivers continue running uninterrupted.
* **Priority Inheritance:** When a high-priority client thread sends a request to a lower-priority Resource Manager thread, the kernel temporarily boosts the ResMgr thread's execution priority to prevent priority inversion.
* **Standard POSIX Abstraction:** Applications interact with custom hardware drivers using uniform POSIX file semantics (`open`, `read`, `write`, `devctl`, `close`).

---

## Key Application Scenarios

* **Hardware Device Drivers:** CAN bus, SPI, UART, PCIe, and sensor interfaces exposed via `/dev/`.
* **Virtual Systems & Gateways:** In-memory global state registers or diagnostic monitors (`/dev/system_status`).
* **Controlled Multi-Client Access:** Safely multiplexing multiple user-space processes attempting to communicate with a single hardware unit.

---

## Common Mistakes / Gotchas

* **Calling `MsgReply()` and also returning a status** – the client gets two replies (error). If you reply yourself, return `_RESMGR_NOREPLY`.
* **Not updating `ocb->offset`** in `read` – clients like `cat` loop forever because EOF is never reached.
* **Skipping `iofunc_*_verify()`** – bypasses permission and open-mode checks.
* **Single-threaded resource manager** with slow hardware calls blocks all clients. Use a thread pool (`thread_pool_create()`) or reply later.
* **Running as non-root without abilities** – `resmgr_attach()` needs `PROCMGR_AID_PATHSPACE`.

---

## Interview Questions

<details>
<summary><b>Q1. What is a resource manager?</b></summary>

A user-space process that registers a pathname and handles POSIX I/O requests (sent as QNX messages) for that path. Drivers, filesystems and many system services are resource managers.
</details>

<details>
<summary><b>Q2. What happens when a client calls open("/dev/mydev")?</b></summary>

libc asks the process manager (`procnto`) who owns the path; it returns the resource manager's node/pid/chid. libc connects and sends an `_IO_CONNECT` message. The resource manager checks permissions, creates an OCB, and replies. The client now has an `fd` (a connection to that resource manager).
</details>

<details>
<summary><b>Q3. Difference between attribute structure and OCB?</b></summary>

`iofunc_attr_t` describes the device (one per device). `iofunc_ocb_t` describes one open session (one per `open()`, holds offset and open mode). Two clients opening the same device share the attr but have separate OCBs.
</details>

<details>
<summary><b>Q4. How is a custom command sent to a driver?</b></summary>

With `devctl(fd, DCMD_xxx, data, size, &info)`. The resource manager handles `_IO_DEVCTL`. It is the QNX equivalent of Linux `ioctl()`.
</details>

<details>
<summary><b>Q5. What are the advantages of user-space drivers?</b></summary>

A crash kills only the driver process (no kernel panic), it can be restarted at runtime, debugged with normal tools (gdb), and runs at a controlled priority.
</details>

<details>
<summary><b>Q6. How does a resource manager handle multiple clients concurrently?</b></summary>

With a thread pool (`thread_pool_create()`); each thread blocks in `dispatch_block()` and handles one message. Shared device state must be protected (the `iofunc` layer can lock the attr structure).
</details>

---

## Remember

**Path → `resmgr_attach()`. Device → attr. Each `open()` → OCB. POSIX call → message → handler → reply once.**

---

## Code References

* [Resource Manager Server (`resmgr_rw_server.cpp`)](../../src/resource_managers/resmgr_rw_server.cpp)
* [Resource Manager Client (`resmgr_rw_client.cpp`)](../../src/resource_managers/resmgr_rw_client.cpp)