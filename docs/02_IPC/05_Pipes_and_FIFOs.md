# Inter-Process Communication (IPC): Pipes and FIFOs

> **In one line:** A one-way **byte stream**: `pipe()` for related processes (parent/child), `mkfifo()` for unrelated processes via a filesystem name. No message boundaries.

## Quick Revision

| Item | Unnamed Pipe | Named Pipe (FIFO) |
| :--- | :--- | :--- |
| Create | `pipe(fd[2])` | `mkfifo(path, mode)` |
| Who can use | Related processes (`fork()`) | Any process knowing the path |
| Ends | `fd[0]` read, `fd[1]` write | `open(O_RDONLY)` / `open(O_WRONLY)` |
| Direction | One-way | One-way |
| Boundaries | None (byte stream) | None (byte stream) |
| Atomic write | `<= PIPE_BUF` bytes | `<= PIPE_BUF` bytes |
| Write with no reader | `SIGPIPE` / `EPIPE` | `SIGPIPE` / `EPIPE` |
| Read with no writer | Returns `0` (EOF) | Returns `0` (EOF) |
| QNX server | `pipe` resource manager | `pipe` resource manager |

Pipes and FIFOs (Named Pipes) are POSIX-standard, unidirectional stream-based IPC mechanisms. In QNX they are provided by the **`pipe` resource manager**, which must be running. They allow processes to exchange unstructured streams of raw bytes.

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
* **Atomic Writes (`PIPE_BUF`):** Writes up to `PIPE_BUF` bytes are guaranteed to be atomic (POSIX minimum is 512; query the real value with `fpathconf(fd, _PC_PIPE_BUF)`). If multiple processes write simultaneously, payloads up to `PIPE_BUF` will not interleave.
* **Kernel Buffering & Blocking:** Writes block if the internal pipe ring buffer fills up. Reads block if the buffer is empty, waking automatically once data arrives.
* **Broken Pipe Signal (`SIGPIPE`):** Writing to a pipe whose reading end has been closed by all readers triggers a `SIGPIPE` signal and sets `errno = EPIPE`.

---

## Key Application Scenarios

* **CLI Redirection & Shell Piping:** Connecting stdout of one process to stdin of another (e.g., `cmd1 | cmd2`).
* **Decoupled Producer-Consumer Workflows:** Stream-oriented data pipelines where discrete message headers/boundaries are managed manually in user application logic.
* **Process Signal Handling / Self-Pipe Trick:** Converting asynchronous signals into readable file descriptor events in event loops.

---

## Common Mistakes / Gotchas

* **Not closing unused ends** after `fork()`: the reader never sees EOF because a write end is still open (often in the reader itself).
* **Assuming one `write()` = one `read()`**: streams merge/split data. Add your own length header or delimiter.
* **FIFO `open()` blocks** until the other side opens. Use `O_NONBLOCK` or start both sides.
* **Unhandled `SIGPIPE`** kills the writer when the reader exits. Ignore the signal and check `EPIPE`.
* On QNX, **`pipe()` fails** if the `pipe` manager is not running.

---

## Interview Questions

<details>
<summary><b>Q1. Pipe vs. FIFO?</b></summary>

Both are one-way byte streams. A pipe has no name and is shared through `fork()`; a FIFO has a filesystem name so unrelated processes can use it.
</details>

<details>
<summary><b>Q2. What is PIPE_BUF?</b></summary>

The maximum write size that is guaranteed atomic. Writes up to this size from different writers will not interleave.
</details>

<details>
<summary><b>Q3. What happens when you write to a pipe with no reader?</b></summary>

The writer gets `SIGPIPE` (default: terminate). If the signal is ignored, `write()` fails with `EPIPE`.
</details>

<details>
<summary><b>Q4. Why doesn't my reader ever get EOF?</b></summary>

Some process (often the reader itself after `fork()`) still holds the write end open. Close all unused write descriptors.
</details>

<details>
<summary><b>Q5. How is `cmd1 | cmd2` implemented?</b></summary>

The shell calls `pipe()`, forks twice, uses `dup2()` to connect `cmd1`'s stdout to the write end and `cmd2`'s stdin to the read end, closes unused ends and `exec`s both commands.
</details>

---

## Remember

**One-way byte stream. Close unused ends. No boundaries. `SIGPIPE` on broken pipe.**

---

## Code References

* [Pipes and FIFOs Demo (`pipe_demo.c`)](../../src/IPC/05_pipes_fifos/pipe_demo.c)