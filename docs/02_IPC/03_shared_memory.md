```markdown
# Inter-Process Communication (IPC): Shared Memory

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

## Code References

* [Shared Header Structure (`shm_common.h`)](../../src/IPC/03_shared_memory/shm_common.h)
* [Producer Implementation (`producer.c`)](../../src/IPC/03_shared_memory/producer.c)
* [Consumer Implementation (`consumer.c`)](../../src/IPC/03_shared_memory/consumer.c)

```

<FollowUp label="Ready to get the source code files (shm_common.h, producer.c, consumer.c) next?" query="Provide the C source code files for shm_common.h, producer.c, and consumer.c to save under src/IPC/03_shared_memory/."/>

```