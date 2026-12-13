# Inter-Process Communication (IPC): Shared Memory

> **In one line:** `shm_open()` + `ftruncate()` + `mmap()` gives two processes the **same physical RAM**; it is the fastest IPC, but **you** must synchronize it (process-shared mutex, semaphore, atomics, or pulses).

## Quick Revision

| Item | Remember |
| :--- | :--- |
| Steps (creator) | `shm_open(O_CREAT)` → `ftruncate()` → `mmap()` |
| Steps (user) | `shm_open()` → `mmap()` |
| Cleanup | `munmap()` + `close()`; creator calls `shm_unlink()` |
| Location | `/dev/shmem/<name>` |
| Speed | Fastest – no kernel involvement after setup |
| Sync | **Not provided** – use `PTHREAD_PROCESS_SHARED` mutex, semaphore, atomics |
| Notify | Pair with pulses / semaphores ("data ready") |
| Use for | Large data: camera frames, audio, sensor arrays |

QNX Shared Memory provides the highest throughput IPC mechanism by mapping identical physical memory pages into the virtual address spaces of multiple processes. Data transfers occur directly via RAM bus reads and writes, completely bypassing the microkernel (`procnto`) after initial setup.

---

## Core Workflow & System Calls

```text
   PROCESS A (Writer/Creator)                       PROCESS B (Reader)
  ----------------------------                     -------------------
               |                                            |
  1. shm_open("/my_shm", O_CREAT|O_RDWR)      1. shm_open("/my_shm", O_RDWR)
               |                                            |
  2. ftruncate(fd, size)                                    |
               |                                            |
  3. mmap(...) -> ptrA                           2. mmap(...) -> ptrB
               |                                            |
               +------------ [ Physical RAM Page ] ---------+
               |                                            |
  4. Writes data to *ptrA                         3. Reads data from *ptrB
     (Zero Kernel Overhead)                          (Zero Kernel Overhead)

```

### 1. `shm_open(const char *name, int oflag, mode_t mode)`

* **Role:** Creates or opens a named shared memory object inside the `/dev/shmem/` path of the QNX system space.
* **Return Value:** Returns a standard file descriptor (`fd`).

### 2. `ftruncate(int fd, off_t length)`

* **Role:** Sets the physical memory allocation size of the shared memory object in bytes (typically aligned to 4 KB page boundaries).

### 3. `mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)`

* **Role:** Maps the shared memory file descriptor into the calling process's virtual address space.
* **Return Value:** Returns a pointer (`void*`) that application code can directly dereference.

### 4. `munmap(void *addr, size_t len)` / `shm_unlink(const char *name)`

* **Role:** Unmaps the memory pages from the process address space and removes the named object reference from `/dev/shmem/`.

---

## Key Architectural Characteristics

* **Zero Kernel Overhead:** After setup, data read/write operations occur at raw hardware memory bus speeds without syscalls or microkernel context switches.
* **Explicit Synchronization Required:** Since the kernel does not regulate access to shared memory pages, processes must use process-shared POSIX mutexes (`PTHREAD_PROCESS_SHARED`), semaphores, or atomic primitives to prevent data corruption.
* **Hybrid Architecture (Shared Memory + Pulses):** In production systems, shared memory is frequently paired with QNX Pulses. Shared memory carries large data payloads (e.g., video frames), while pulses serve as lightweight asynchronous wake-up signals.

---

## Key Application Scenarios

* **High-Bandwidth Media Streaming:** Transferring raw camera frames, audio buffers, or display graphics buffers between driver stacks and applications.
* **High-Frequency Sensor Array Access:** Writing high-rate telemetry or sensor datasets accessed by multiple monitoring threads.
* **In-Memory Global State Tables:** Real-time state stores accessed simultaneously by multiple control services.

---

## Common Mistakes / Gotchas

* **Storing pointers** inside shared memory: each process may map it at a **different virtual address**. Store offsets instead.
* **Normal mutex in shared memory** does not work across processes. Set `pthread_mutexattr_setpshared(PTHREAD_PROCESS_SHARED)`.
* **Reader starts before writer** called `ftruncate()` → size 0 → `mmap()` fails or `SIGBUS`.
* **Forgetting `shm_unlink()`** leaves the object in `/dev/shmem` after the processes exit.
* **Process dies while holding the mutex** → others block forever. Consider robust mutexes or a different notification design.

---

## Interview Questions

<details>
<summary><b>Q1. Why is shared memory the fastest IPC?</b></summary>

After setup, both processes read/write the same physical pages directly. No system calls, no context switches, no copies.
</details>

<details>
<summary><b>Q2. What are the steps to create and use shared memory?</b></summary>

Creator: `shm_open(name, O_CREAT|O_RDWR)` → `ftruncate(fd, size)` → `mmap()`. User: `shm_open(name, O_RDWR)` → `mmap()`. Cleanup: `munmap()`, `close()`, and `shm_unlink()` by the owner.
</details>

<details>
<summary><b>Q3. How do you synchronize access to shared memory?</b></summary>

Put a mutex/condvar inside the shared region with the `PTHREAD_PROCESS_SHARED` attribute, use named POSIX semaphores, lock-free atomics/ring buffers, or notify with pulses.
</details>

<details>
<summary><b>Q4. Shared memory vs. message passing – when to choose which?</b></summary>

Shared memory for large or high-rate data. Message passing for commands, control and request/response (built-in sync, priority inheritance, clean ownership). Common pattern: data in shared memory, notification via pulse.
</details>

<details>
<summary><b>Q5. Why can't you store pointers in shared memory?</b></summary>

Each process can map the region at a different virtual address, so a pointer valid in one process is garbage in another. Store offsets from the base address.
</details>

---

## Remember

**open → truncate → mmap. Fastest, but no built-in sync. Store offsets, not pointers. Unlink when done.**

---

## Code References

* [Shared Header Structure (`shm_common.h`)](../../src/IPC/03_shared_memory/shm_common.h)
* [Producer Implementation (`producer.c`)](../../src/IPC/03_shared_memory/producer.c)
* [Consumer Implementation (`consumer.c`)](../../src/IPC/03_shared_memory/consumer.c)