# QNX Interview Cheat Sheet (Last-Minute Revision)

> Read this page right before an interview. Each line links to the detailed doc.

---

## 1. RTOS & QNX Architecture → [details](01_qnx_fundamentals/00_rtos_and_qnx_architecture.md)

* **RTOS** = bounded, predictable response time. *Predictable > fast.*
* **Hard / Firm / Soft** real-time = failure / useless result / degraded quality.
* **QNX Neutrino** = POSIX, **microkernel**, hard real-time OS (BlackBerry QNX).
* **`procnto`** = microkernel (threads, scheduling, IPC, sync, timers, interrupts) + process manager (processes, memory, pathnames).
* Drivers, filesystems and networking are **user-space processes** (resource managers).
* **Driver crash ≠ kernel crash** → restart the driver.
* **Message passing** is the "software bus" connecting everything.
* Certified: **ISO 26262 ASIL D, IEC 61508 SIL 3, IEC 62304**.

## 2. Boot → [details](01_qnx_fundamentals/01_boot_process.md)

* **IPL/Bootloader → `startup-*` → `procnto` → boot script.**
* **IFS** built by `mkifs` from a **buildfile**.
* `startup` builds the **system page** (hardware description).
* Use `waitfor /dev/xxx` to avoid boot races.

## 3. Scheduling → [details](01_qnx_fundamentals/02_deterministic_scheduling_latency.md)

* Priorities **0–255**, 0 = idle, user default range 1–63.
* **Highest READY thread always runs**; scheduling is **per thread**.
* `SCHED_FIFO` (no timeslice), `SCHED_RR` (timeslice ≈ 4 ticks), `SCHED_SPORADIC` (budget + replenishment).
* **Priority inversion** → fixed by **priority inheritance** (mutexes + messages).
* **ISR** minimal → **IST** (thread) does the work. Prefer `InterruptAttachEvent()`.
* Low-priority starvation is **by design**; use **Adaptive Partitioning** for CPU budgets.

## 4. Multicore (SMP) → [details](01_qnx_fundamentals/03_multicore_systems(SMP)_memory_architecture.md)

* **SMP** (one OS, all cores), **AMP** (OS per core), **BMP** (SMP + threads bound to cores).
* **Runmask/affinity**: `ThreadCtl(_NTO_TCTL_RUNMASK)`, `on -C`.
* **False sharing**: different vars, same 64-B cache line → pad with `alignas(64)`.
* **MESI**: Modified, Exclusive, Shared, Invalid.
* Use **atomics / barriers**, not `volatile`, for cross-core data.

## 5. IPC → [details](02_IPC/08_ipc_master_datasheet.md)

| IPC | Key Fact |
| :--- | :--- |
| [Native Message](02_IPC/01_native_messages.md) | `MsgSend` → `MsgReceive` → `MsgReply`; SEND → REPLY blocked; server inherits client priority |
| [Pulse](02_IPC/02_pulses.md) | 8-bit code + 32-bit value, non-blocking, `rcvid == 0`, no reply |
| [Shared Memory](02_IPC/03_shared_memory.md) | `shm_open` → `ftruncate` → `mmap`; fastest; you sync it; store offsets not pointers |
| [Message Queue](02_IPC/04_message_queue.md) | `mq_open/send/receive`; priority ordered; needs `mqueue` server |
| [Pipe / FIFO](02_IPC/05_Pipes_and_FIFOs.md) | One-way byte stream; `PIPE_BUF` atomic; `SIGPIPE`; needs `pipe` server |
| [UNIX Socket](02_IPC/06_unix_sockets.md) | Local bidirectional socket; FD passing (`SCM_RIGHTS`); `unlink` before `bind` |
| [RPC](02_IPC/07_RPC.md) | Stubs + marshalling; every QNX POSIX I/O call is an RPC over messages |

* **Rule:** control → messages, events → pulses, bulk data → shared memory.
* **Deadlock rule:** `MsgSend()` only "up" the hierarchy, pulse "down".

## 6. Resource Managers → [details](03_resource_managers/01_resource_managers.md)

* User-space server owning a path (`resmgr_attach()`).
* `iofunc_attr_t` = **device** (1 per device), `iofunc_ocb_t` = **open session** (1 per `open()`).
* `open()` → `_IO_CONNECT`, `read()` → `_IO_READ`, `write()` → `_IO_WRITE`, `devctl()` → `_IO_DEVCTL`.
* Loop: `dispatch_block()` → `dispatch_handler()`.
* **Reply exactly once** (`MsgReply()` + `_RESMGR_NOREPLY`, or return status).

## 7. Communication Protocols → [details](04_communication_protocols/06_com_prot_master_datasheet.md)

| Protocol | Key Fact |
| :--- | :--- |
| [UART](04_communication_protocols/01_UART.md) | No clock, same baud; 8N1 = 10 bits/byte; `/dev/serN` + `termios` |
| [RS-232](04_communication_protocols/02_RS232.md) | UART at ±12 V inverted; ~15 m; pins 2 RX / 3 TX / 5 GND; null modem |
| [SPI](04_communication_protocols/03_SPI.md) | SCLK/MOSI/MISO/CS; full duplex; CPOL/CPHA modes 0–3; no ACK |
| [I2C](04_communication_protocols/04_I2C.md) | SCL/SDA + pull-ups; 7-bit address; ACK; repeated START for reads |
| [CAN](04_communication_protocols/05_CAN.md) | Differential; 120 Ω × 2; lowest ID wins; 8 B (FD 64 B); Bus Off |
| [Aurora](04_communication_protocols/07_Aurora.md) | FPGA Gbps lanes; 8B/10B or 64B/66B; point-to-point |

* In QNX all are **resource managers**: `open()` + `read()`/`write()` + `devctl()`.

---

## 8. Top 15 Rapid-Fire Questions

1. **RTOS vs GPOS?** Determinism/bounded latency vs throughput/fairness.
2. **Why microkernel?** Fault isolation, restartable drivers, small certifiable kernel.
3. **What is `procnto`?** Microkernel + process manager in one binary.
4. **Boot order?** IPL → startup → procnto → boot script.
5. **How many priorities?** 256 (0–255); 0 = idle.
6. **FIFO vs RR?** RR adds a timeslice among equal priorities.
7. **Priority inversion fix?** Priority inheritance.
8. **Message thread states?** Client SEND-blocked → REPLY-blocked; server RECEIVE-blocked.
9. **Pulse vs message?** Async 40-bit, no reply vs sync, any size, reply.
10. **Fastest IPC?** Shared memory (+ pulse for notification).
11. **attr vs OCB?** Device vs per-open session.
12. **`devctl()`?** QNX's `ioctl()` – custom driver commands.
13. **SPI vs I2C?** Fast/4-wire/full-duplex/no-ACK vs slow/2-wire/half-duplex/addressed/ACK.
14. **CAN arbitration?** Bitwise, dominant 0 wins, lowest ID = highest priority.
15. **False sharing fix?** Align/pad per-core data to the cache line (64 B).
