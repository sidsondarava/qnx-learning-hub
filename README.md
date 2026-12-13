# QNX Neutrino RTOS - Learning & Implementation Hub

Interview-oriented notes and runnable examples for QNX Neutrino, IPC, resource managers and embedded communication protocols.

> **Short on time?** Read the [Interview Cheat Sheet](docs/00_interview_cheatsheet.md).

---

## How Each Topic Is Organized

Every doc uses the same layout so revision is fast:

1. **In one line** – the single sentence to remember.
2. **Quick Revision** – table of key facts.
3. **Details** – concepts, diagrams, APIs, QNX vs. Linux.
4. **Common Mistakes / Gotchas** – what goes wrong in practice.
5. **Interview Questions** – click to expand answers.
6. **Remember** – one-line takeaway.
7. **Code References** – link to the demo source.

**Revision tip:** read sections 1, 2 and 6 of every doc for a full revision; try answering the interview questions before expanding them.

---

## Study Path

### 1. QNX Fundamentals

| # | Topic | Code |
| :--- | :--- | :--- |
| 0 | [What is an RTOS & QNX Architecture](docs/01_qnx_fundamentals/00_rtos_and_qnx_architecture.md) | – |
| 1 | [Boot Process](docs/01_qnx_fundamentals/01_boot_process.md) | – |
| 2 | [Deterministic Scheduling & Latency](docs/01_qnx_fundamentals/02_deterministic_scheduling_latency.md) | [scheduling_demo.cpp](src/deterministic_scheduling_latency/scheduling_demo.cpp) |
| 3 | [Multicore (SMP) & Memory Architecture](docs/01_qnx_fundamentals/03_multicore_systems(SMP)_memory_architecture.md) | [smp_affinity_demo.cpp](src/multicore_systems(SMP)_memory_architecture/smp_affinity_demo.cpp) |

### 2. Inter-Process Communication (IPC)

| # | Topic | Code |
| :--- | :--- | :--- |
| 1 | [Native Messages](docs/02_IPC/01_native_messages.md) | [server.c](src/IPC/01_native_messages/server.c), [client.c](src/IPC/01_native_messages/client.c) |
| 2 | [Pulses](docs/02_IPC/02_pulses.md) | [pulse_demo.c](src/IPC/02_pulses/pulse_demo.c) |
| 3 | [Shared Memory](docs/02_IPC/03_shared_memory.md) | [producer.c](src/IPC/03_shared_memory/producer.c), [consumer.c](src/IPC/03_shared_memory/consumer.c) |
| 4 | [POSIX Message Queues](docs/02_IPC/04_message_queue.md) | [mq_demo.c](src/IPC/04_message_queue/mq_demo.c) |
| 5 | [Pipes & FIFOs](docs/02_IPC/05_Pipes_and_FIFOs.md) | [pipe_demo.c](src/IPC/05_pipes_fifos/pipe_demo.c) |
| 6 | [UNIX Domain Sockets](docs/02_IPC/06_unix_sockets.md) | [unix_server.c](src/IPC/06_unix_sockets/unix_server.c), [unix_client.c](src/IPC/06_unix_sockets/unix_client.c) |
| 7 | [RPC](docs/02_IPC/07_RPC.md) | [rpc_server.cpp](src/IPC/07_rpc/rpc_server.cpp), [rpc_client.cpp](src/IPC/07_rpc/rpc_client.cpp) |
| ★ | [IPC Master Datasheet (comparison)](docs/02_IPC/08_ipc_master_datasheet.md) | – |

### 3. Resource Managers

| # | Topic | Code |
| :--- | :--- | :--- |
| 1 | [Resource Managers](docs/03_resource_managers/01_resource_managers.md) | [resmgr_rw_server.cpp](src/resource_managers/resmgr_rw_server.cpp), [resmgr_rw_client.cpp](src/resource_managers/resmgr_rw_client.cpp) |

### 4. Communication Protocols

| # | Topic | Code |
| :--- | :--- | :--- |
| 1 | [UART](docs/04_communication_protocols/01_UART.md) | [uart_demo.cpp](src/communication_protocols/uart_demo.cpp) |
| 2 | [RS-232](docs/04_communication_protocols/02_RS232.md) | (uses UART code) |
| 3 | [SPI](docs/04_communication_protocols/03_SPI.md) | [spi_demo.cpp](src/communication_protocols/spi_demo.cpp) |
| 4 | [I2C](docs/04_communication_protocols/04_I2C.md) | [i2c_demo.cpp](src/communication_protocols/i2c_demo.cpp) |
| 5 | [CAN](docs/04_communication_protocols/05_CAN.md) | [CAN_demo.cpp](src/communication_protocols/CAN_demo.cpp) |
| 6 | [Aurora](docs/04_communication_protocols/07_Aurora.md) | [aurora_demo.cpp](src/communication_protocols/aurora_demo.cpp) |
| ★ | [Protocols Master Datasheet (comparison)](docs/04_communication_protocols/06_com_prot_master_datasheet.md) | – |

---

## Revision Plan

| When | What to read |
| :--- | :--- |
| 1 week before | All docs fully, run the demos |
| 1 day before | "Quick Revision" + "Interview Questions" of every doc |
| 1 hour before | [Interview Cheat Sheet](docs/00_interview_cheatsheet.md) + both master datasheets |