Here is the updated Markdown text for `docs/02_pulses.md` using your exact path structure:

```markdown
# Inter-Process Communication (IPC): Pulse Messages

QNX Pulses are fast, non-blocking, asynchronous IPC primitives. They deliver a small, fixed 40-bit payload managed directly by the microkernel (`procnto`) without forcing the sender to wait for a reply.

---

## Core Asynchronous Workflow & APIs

```text
SENDER (or ISR)                                 RECEIVER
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

* **Role:** Issued by the Sender or ISR to transmit a 40-bit pulse.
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
* **System / Kernel Pulses (`-128` to `-1`):** Generated automatically by the microkernel to notify processes of system events:
* `_PULSE_CODE_UNBLOCK` (`-1`): Client unblocked or timed out.
* `_PULSE_CODE_DISCONNECT` (`-2`): Client detached from server.
* `_PULSE_CODE_COIDDEATH` (`-3`): Client process died unexpectedly.



---

## Key Architectural Characteristics

* **Asynchronous & Non-Blocking:** Sender continues execution immediately, making pulses ideal for high-rate event loops.
* **ISR Safe:** Does not allocate dynamic memory or block execution, allowing safe execution directly inside Hardware Interrupt Service Routines.
* **Kernel Queueing:** If the receiver is busy, pulses are queued on the target channel in priority order.
* **Fixed Payload:** Carries exactly 40 bits (8-bit code + 32-bit value).

---

## Key Application Scenarios

* **Hardware Interrupt Handling:** ISR dispatches a pulse event to wake up a high-priority driver thread without blocking the interrupt line.
* **Timer & Event Notifications:** POSIX timers (`timer_create`) use `SIGEV_PULSE_INIT` to fire pulses periodically into an event loop.
* **Non-Blocking Telemetry:** High-frequency background tasks send metrics without blocking their primary processing loops.

---

## Code References

* [Pulse Communication Demo (`pulse_demo.c`)](../../src/IPC/02_pulses/pulse_demo.c)

```

```