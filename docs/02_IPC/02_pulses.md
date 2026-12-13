# Inter-Process Communication (IPC): Pulse Messages

> **In one line:** A pulse is a tiny **non-blocking** message (8-bit code + 32-bit value) delivered to a channel; the receiver gets it from `MsgReceive()` with `rcvid == 0` and **never replies**.

## Quick Revision

| Item | Remember |
| :--- | :--- |
| Type | Asynchronous, sender never blocks |
| Payload | 40 bits = `code` (8-bit) + `value` (32-bit) |
| Send | `MsgSendPulse(coid, prio, code, value)` |
| Receive | `MsgReceive()` returns `rcvid == 0` |
| Reply | **No reply** |
| User codes | `_PULSE_CODE_MINAVAIL` (0) .. `_PULSE_CODE_MAXAVAIL` (127) |
| Kernel codes | Negative, e.g. `_PULSE_CODE_UNBLOCK`, `_PULSE_CODE_DISCONNECT`, `_PULSE_CODE_COIDDEATH` |
| From ISR / timer | Fill a `sigevent` with `SIGEV_PULSE_INIT()`; the kernel delivers it |
| Typical use | Interrupt → thread wake-up, timers, server → client notification |

QNX Pulses are fast, non-blocking, asynchronous IPC primitives. They deliver a small, fixed 40-bit payload managed directly by the microkernel (`procnto`) without forcing the sender to wait for a reply.

---

## Core Asynchronous Workflow & APIs

```text
SENDER (thread / timer / interrupt event)       RECEIVER
-----------------                               ----------
      |                                                |
      |--- 1. MsgSendPulse(coid, ...) -------------->| (Queued in channel)
      |    (Sender NEVER blocks)                       |
      v                                                |--- 2. MsgReceive()
(Continues execution)                                  |    Returns rcvid == 0
                                                       |    (Processes pulse...)
                                                       v

```

### 1. `MsgSendPulse(coid, priority, code, value)`

* **Role:** Issued by a sending thread to transmit a 40-bit pulse. (Interrupts and timers do not call this function; they deliver a pulse via a `sigevent` initialized with `SIGEV_PULSE_INIT()`.)
* **Non-Blocking:** Delivers the payload to the kernel and returns immediately without waiting for the receiver.

### 2. `MsgReceive(chid, &pulse, sizeof(pulse), NULL)`

* **Role:** Issued by the Receiver to fetch incoming messages or pulses.
* **Return Value Check:**
* `rcvid > 0`: Standard synchronous Native Message.
* `rcvid == 0`: QNX Pulse message arrived.



### 3. Pulse Structure (`_pulse`)

* **`code`:** 8-bit identifier (`-128` to `127`).
* **`value`:** 32-bit payload (`integer value.sival_int` or pointer).

---

## Pulse Code Ranges

* **User Pulses (`0` to `127`):** Custom application events defined using `_PULSE_CODE_MINAVAIL + N`.
* **System / Kernel Pulses (negative codes):** Generated automatically by the microkernel to notify processes of system events:
* `_PULSE_CODE_UNBLOCK`: A REPLY-blocked client wants to unblock (signal or timeout).
* `_PULSE_CODE_DISCONNECT`: All connections from a client are detached.
* `_PULSE_CODE_COIDDEATH`: A connection's server process died.



---

## Key Architectural Characteristics

* **Asynchronous & Non-Blocking:** Sender continues execution immediately, making pulses ideal for high-rate event loops.
* **Interrupt Friendly:** An ISR cannot block or call most APIs, but it can **return a `sigevent`** configured as a pulse (or use `InterruptAttachEvent()`), and the kernel delivers the pulse to the driver thread.
* **Kernel Queueing:** If the receiver is busy, pulses are queued on the target channel in priority order.
* **Fixed Payload:** Carries exactly 40 bits (8-bit code + 32-bit value).

---

## Key Application Scenarios

* **Hardware Interrupt Handling:** The interrupt delivers a pulse event that wakes a high-priority driver thread (IST).
* **Timer & Event Notifications:** POSIX timers (`timer_create`) use `SIGEV_PULSE_INIT` to fire pulses periodically into an event loop.
* **Non-Blocking Telemetry:** High-frequency background tasks send metrics without blocking their primary processing loops.

---

## Common Mistakes / Gotchas

* **Replying to a pulse** (`rcvid == 0`) is an error – there is no one waiting.
* **Using pulses for data** – only 40 bits. For bulk data, use shared memory and send a pulse as the "data ready" signal.
* **Not handling kernel pulses** like `_PULSE_CODE_DISCONNECT` in a server leaks per-client resources.
* **Pulses can fail** if the kernel cannot allocate memory to queue them – check the return value.

---

## Interview Questions

<details>
<summary><b>Q1. Message vs. pulse?</b></summary>

Message: synchronous, any size, sender blocks until reply. Pulse: asynchronous, 40 bits, sender never blocks, no reply.
</details>

<details>
<summary><b>Q2. How does the server tell a pulse from a message?</b></summary>

`MsgReceive()` returns `rcvid == 0` for a pulse and `rcvid > 0` for a message. The pulse data is in a `struct _pulse` (`code`, `value`).
</details>

<details>
<summary><b>Q3. How does an interrupt wake a thread using a pulse?</b></summary>

The driver prepares a `sigevent` with `SIGEV_PULSE_INIT()` and attaches it with `InterruptAttachEvent()` (or the ISR returns it). On interrupt, the kernel queues the pulse to the channel; the driver thread waiting in `MsgReceive()` wakes up.
</details>

<details>
<summary><b>Q4. How can a server notify a client without risking deadlock?</b></summary>

The server sends a pulse (or delivers a client-provided `sigevent` with `MsgDeliverEvent()`). Pulses do not block, so the send hierarchy is not violated.
</details>

<details>
<summary><b>Q5. What is a typical shared memory + pulse design?</b></summary>

Producer writes a large frame into shared memory, then sends a pulse with the buffer index in `value`. The consumer wakes on the pulse and reads the frame directly from shared memory.
</details>

---

## Remember

**Pulse = tiny, async, no reply, `rcvid == 0`. Interrupts and timers wake threads with pulses.**

---

## Code References

* [Pulse Communication Demo (`pulse_demo.c`)](../../src/IPC/02_pulses/pulse_demo.c)