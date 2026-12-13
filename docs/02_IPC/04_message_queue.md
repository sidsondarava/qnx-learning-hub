# Inter-Process Communication (IPC): POSIX Message Queues

> **In one line:** A named, buffered, **priority-ordered** mailbox: senders `mq_send()` and continue, receivers `mq_receive()` the highest-priority oldest message; message boundaries are preserved.

## Quick Revision

| Item | Remember |
| :--- | :--- |
| Type | Asynchronous (buffered) |
| Name | Must start with `/` (e.g., `/my_queue`) |
| Open | `mq_open(name, flags, mode, &attr)` |
| Capacity | `mq_maxmsg` messages × `mq_msgsize` bytes |
| Order | Highest priority first, FIFO within same priority |
| Queue full | `mq_send()` blocks (or `EAGAIN` with `O_NONBLOCK`) |
| Receive buffer | Must be `>= mq_msgsize` else `EMSGSIZE` |
| Notify | `mq_notify()` with a `sigevent` (signal / pulse / thread) |
| QNX server | `mqueue` resource manager must be running |
| Cleanup | `mq_close()` + `mq_unlink()` |

POSIX Message Queues enable asynchronous, discrete message passing across processes using named system objects (`/name`). A queue manager allocates and manages an internal message buffer, allowing processes to exchange data without needing to execute simultaneously.

---

## Core Asynchronous Workflow & APIs

```text
PRODUCER PROCESS                                 CONSUMER PROCESS
----------------                                 ----------------
       |                                                |
 1. mq_open("/my_queue", O_CREAT|O_WRONLY)        1. mq_open("/my_queue", O_RDONLY)
       |                                                |
 2. mq_send(mqdes, msg, len, prio)                      |
       |---> [ Kernel Ring Buffer / Queue ]             |
       v      (Stores messages in Priority Order)       |
(Continues)                                             v
                                                  2. mq_receive(mqdes, msg, len, &prio)
                                                     (Retrieves highest-priority message)

```

### 1. `mq_open(const char *name, int oflag, mode_t mode, struct mq_attr *attr)`

* **Role:** Creates or opens a POSIX message queue object identified by a name formatted as `/name`.
* **Attributes (`struct mq_attr`):** Configures queue capacity:
* `mq_maxmsg`: Maximum number of messages allowed in the queue at once.
* `mq_msgsize`: Maximum payload size (in bytes) per message.



### 2. `mq_send(mqd_t mqdes, const char *msg_ptr, size_t msg_len, unsigned int msg_prio)`

* **Role:** Enqueues a message into the kernel buffer.
* **Priority Handling:** Inserts the message into the queue based on `msg_prio` (higher values are placed closer to the front of the queue).
* **Blocking Behavior:** Blocks if the queue buffer is full (`mq_maxmsg` reached), unless `O_NONBLOCK` is passed during `mq_open`.

### 3. `mq_receive(mqd_t mqdes, char *msg_ptr, size_t msg_len, unsigned int *msg_prio)`

* **Role:** Dequeues the highest-priority, oldest message from the kernel buffer.
* **Buffer Rule:** `msg_len` passed to `mq_receive()` must be greater than or equal to the queue's `mq_msgsize` attribute, or the call fails with `EMSGSIZE`.

### 4. `mq_close(mqd_t mqdes)` / `mq_unlink(const char *name)`

* **Role:** Closes the caller's queue descriptor (`mq_close`) and removes the named queue reference from system space once all processes close their descriptors (`mq_unlink`).

---

## Key Architectural Characteristics

* **Priority-Based Sorting:** Messages are not strictly FIFO (First-In, First-Out). Higher-priority messages (`msg_prio = 10`) bypass lower-priority messages (`msg_prio = 1`) waiting in the buffer.
* **Kernel-Buffered Asynchrony:** The sender deposits data into kernel memory and immediately resumes execution without waiting for a receiver.
* **Discrete Message Boundaries:** Unlike stream sockets or pipes, message queues preserve exact message lengths. Receiving operations do not merge or split distinct sent messages.

---

## QNX Implementation Detail (`mqueue` Server)

* In QNX Neutrino, POSIX message queues are **not** inside the microkernel. They are provided by the **`mqueue` resource manager**, which must be started (e.g., from the boot script).
* Queues appear under `/dev/mqueue/`. Internally, `mq_send()` / `mq_receive()` are QNX messages to the `mqueue` server, so each operation costs a message pass plus a copy into the queue buffer.

---

## Key Application Scenarios

* **Asynchronous Command Logging & Telemetry:** Low-priority background logging services processing telemetry packets from high-priority tasks.
* **Priority Event Dispatching:** Distributing system alarms or emergency shut-off notifications where urgent commands must preempt standard task messages.
* **Decoupled Producer-Consumer Workflows:** Workflows where producers generate bursts of data that consumers process at varying speeds.

---

## Common Mistakes / Gotchas

* **`mq_open()` fails with `ENOSYS`/`ENOENT`** on QNX – the `mqueue` server is not running.
* **Receive buffer too small** → `EMSGSIZE`. Always size it with `mq_getattr()`.
* **Queue name without leading `/`** is not portable.
* **Forgetting `mq_unlink()`** leaves old messages in the queue for the next run.
* **Attributes ignored** – `attr` only applies when the queue is **created** (`O_CREAT`).

---

## Interview Questions

<details>
<summary><b>Q1. Message queue vs. pipe?</b></summary>

Message queues keep message boundaries and support priorities; pipes are unstructured byte streams in FIFO order.
</details>

<details>
<summary><b>Q2. Message queue vs. QNX native message?</b></summary>

Queue: asynchronous, buffered, sender does not wait for the receiver, POSIX portable. Native message: synchronous, no buffer, sender waits for reply, priority inheritance, faster.
</details>

<details>
<summary><b>Q3. What happens when the queue is full?</b></summary>

`mq_send()` blocks until space is available, or returns `EAGAIN` if the queue was opened with `O_NONBLOCK`. `mq_timedsend()` lets you block with a timeout.
</details>

<details>
<summary><b>Q4. How are messages ordered?</b></summary>

By priority (higher first). Among equal priorities, FIFO.
</details>

<details>
<summary><b>Q5. How do you get notified without blocking in mq_receive()?</b></summary>

Use `mq_notify()` with a `sigevent` (signal, pulse or thread) that fires when a message arrives in an empty queue.
</details>

---

## Remember

**Named mailbox, async, priority-ordered, boundaries kept. QNX needs the `mqueue` server.**

---

## Code References

* [Message Queue Demo (`mq_demo.c`)](../../src/IPC/04_message_queue/mq_demo.c)