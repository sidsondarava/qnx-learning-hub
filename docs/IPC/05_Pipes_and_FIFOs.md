```markdown
# Inter-Process Communication (IPC): Pipes and FIFOs

Pipes and FIFOs (Named Pipes) are POSIX-standard, unidirectional stream-based IPC mechanisms managed by the microkernel (`procnto` or pipe manager server). They allow processes to exchange unstructured streams of raw bytes.

---

## Core Workflow & System Calls

```text
       UNNAMED PIPE                                 NAMED PIPE (FIFO)
--------------------------                     --------------------------
1. pipe(pipefd)                                1. mkfifo("/tmp/my_fifo", 0666)
   - Read end:  pipefd[0]                         - Creates node in filesystem
   - Write end: pipefd[1]
                                               2. Process A (Writer):
2. fork()                                         open("/tmp/my_fifo", O_WRONLY)
   - Parent inherits descriptors               
   - Child inherits descriptors                3. Process B (Reader):
                                                  open("/tmp/my_fifo", O_RDONLY)
3. Data Transfer:                              
   write(pipefd[1], ...)                       4. Data Transfer:
   read(pipefd[0], ...)                           write(fd_write, ...)
                                                  read(fd_read, ...)

```

### 1. Unnamed Pipes (`pipe`)

* **`pipe(int pipefd[2])`**: Creates an anonymous pipe buffer in kernel memory.
* **Scope**: Restricted exclusively to process hierarchies (parent-child or sibling processes created via `fork()`).
* **Descriptors**: `pipefd[0]` is opened for reading; `pipefd[1]` is opened for writing.

### 2. Named Pipes (`mkfifo` / `open`)

* **`mkfifo(const char *pathname, mode_t mode)`**: Creates a named FIFO node in the filesystem namespace (e.g., `/tmp/my_fifo`).
* **Scope**: Unrelated processes across the system can open the FIFO by name without sharing a common ancestor.
* **Synchronization**: Opening a FIFO for `O_RDONLY` blocks until another process opens it for `O_WRONLY` (and vice versa), ensuring mutual rendezvous before transfer begins.

---

## Key Architectural Characteristics

* **Unstructured Byte Stream:** Pipes do not preserve message boundaries (unlike Message Queues). Multiple `write()` calls may be coalesced into a single `read()`, or a single `write()` may require multiple `read()` calls.
* **Atomic Writes (`PIPE_BUF`):** Writes up to `PIPE_BUF` bytes (typically 4,096 bytes on QNX) are guaranteed to be atomic. If multiple processes write simultaneously, payloads under `PIPE_BUF` will not interleave.
* **Kernel Buffering & Blocking:** Writes block if the internal pipe ring buffer fills up. Reads block if the buffer is empty, waking automatically once data arrives.
* **Broken Pipe Signal (`SIGPIPE`):** Writing to a pipe whose reading end has been closed by all readers triggers a `SIGPIPE` signal and sets `errno = EPIPE`.

---

## Key Application Scenarios

* **CLI Redirection & Shell Piping:** Connecting stdout of one process to stdin of another (e.g., `cmd1 | cmd2`).
* **Decoupled Producer-Consumer Workflows:** Stream-oriented data pipelines where discrete message headers/boundaries are managed manually in user application logic.
* **Process Signal Handling / Self-Pipe Trick:** Converting asynchronous signals into readable file descriptor events in event loops.

---

## Code References

* [Pipes and FIFOs Demo (`pipe_demo.c`)](../../src/IPC/05_pipes_fifos/pipe_demo.c)