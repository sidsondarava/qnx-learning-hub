```markdown
# Inter-Process Communication (IPC): POSIX Message Queues

POSIX Message Queues enable asynchronous, discrete message passing across processes using named system objects (`/name`). The microkernel (`procnto` or `mqueue` server) allocates and manages an internal message buffer, allowing processes to exchange data without needing to execute simultaneously.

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

## QNX Implementation Detail (`mqueue` vs. Kernel Direct)

* In QNX Neutrino, POSIX message queues are provided either via the microkernel directly or by launching the external queue manager server (`mqueue`).
* Creating queues under `/dev/mqueue` allocates ring buffers managed directly by system memory resources.

---

## Key Application Scenarios

* **Asynchronous Command Logging & Telemetry:** Low-priority background logging services processing telemetry packets from high-priority tasks.
* **Priority Event Dispatching:** Distributing system alarms or emergency shut-off notifications where urgent commands must preempt standard task messages.
* **Decoupled Producer-Consumer Workflows:** Workflows where producers generate bursts of data that consumers process at varying speeds.

---

## Code References

* [Message Queue Demo (`mq_demo.c`)](../../src/IPC/04_message_queue/mq_demo.c)