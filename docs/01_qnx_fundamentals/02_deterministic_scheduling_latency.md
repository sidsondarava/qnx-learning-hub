# Phase 1: QNX Fundamentals – Deterministic Scheduling & Latency

> **In one line:** QNX always runs the **highest-priority READY thread**, immediately preempting lower ones; the policy (FIFO / RR / Sporadic) only matters between threads of the **same** priority.

## Quick Revision

| Item | Value / Rule |
| :--- | :--- |
| Priority levels | 0–255 (higher number = higher priority) |
| Priority 0 | Idle thread only |
| Unprivileged range | 1–63 (higher needs `PROCMGR_AID_PRIORITY`) |
| Scheduled entity | **Thread** (not process) |
| `SCHED_FIFO` | Runs until it blocks / yields / is preempted |
| `SCHED_RR` | FIFO + timeslice (4 × clock tick, ~4 ms) |
| `SCHED_SPORADIC` | Budget at normal priority, drops to low priority when budget is used up |
| Priority inversion fix | **Priority inheritance** (mutexes and message passing) |
| Interrupt model | Short **ISR** → event/pulse → user-space **IST** does the work |

---

## 1. What is Deterministic Scheduling?

In a Hard Real-Time Operating System (RTOS) like QNX, scheduling focuses on **absolute timing predictability** rather than high average throughput. Determinism guarantees that when an event occurs, the system responds within a strictly bounded, predictable timeframe, regardless of background system load.

---

## 2. Why Do We Need It?

Standard desktop and server operating systems use "fair" schedulers designed to give every process a portion of the CPU. In safety-critical embedded applications (such as automotive braking, industrial robotics, or flight control systems), fairness causes timing failures:

* A high-priority control task must execute **immediately**, even if it completely starves low-priority UI or logging tasks.
* Missing a hard execution deadline is treated as a system-level failure.

---

## 3. QNX Mechanism: Preemptive Fixed-Priority

The QNX microkernel (`procnto`) uses a strictly preemptive, priority-driven execution model.

* **256 Priority Levels (`0` to `255`):**
* `0`: Reserved for the System Idle Thread.
* `1` to `63`: Default range for unprivileged user-space threads.
* `64` to `255`: Privileged real-time threads (requires `PROCMGR_AID_PRIORITY` capability).


* **Array-Based Run Queues:** The microkernel maintains 256 active run queues. The scheduler executes the first thread waiting in the highest-numbered queue that contains a `READY` thread.
* **Immediate Preemption:** The instant a higher-priority thread transitions to `READY` (e.g., waking from an interrupt, timer, or unblocking IPC payload), the microkernel instantly halts the running lower-priority thread, saves its context, and context-switches to the higher-priority thread.

---

## 4. Scheduling Policies: FIFO, Round-Robin, and Sporadic

Scheduling policies are assigned on a **per-thread basis**. They dictate how threads share execution time **only among other threads running at the exact same priority level**. A higher-priority thread *always* preempts a lower-priority thread, regardless of the policy assigned.

### A. FIFO (`SCHED_FIFO`)

* **Mechanism:** The thread runs indefinitely until it voluntarily yields (`sched_yield()`), blocks (waiting on a mutex, IPC message, or I/O), or is preempted by a higher-priority thread.
* **Timeslice:** None.
* **Use Case:** Time-critical, short-duration Interrupt Service Threads (ISTs) and driver event handlers that must run to completion without interruption.

### B. Round-Robin (`SCHED_RR`)

* **Mechanism:** Operates identically to `SCHED_FIFO`, but attaches a strict timeslice (typically 4 times the system tick, e.g., 4 ms). If the thread consumes its full timeslice without blocking, the kernel moves it to the tail of its priority queue, giving equal-priority threads a turn.
* **Timeslice:** 4 system ticks (configurable).
* **Use Case:** Worker thread pools or compute tasks at identical priority levels that need shared CPU access.

### C. Sporadic (`SCHED_SPORADIC`)

* **Mechanism:** Prevents hardware "interrupt storms" from starving the rest of the OS. A thread executes at a high priority until it consumes a allocated "Execution Budget". Once exhausted, the kernel temporarily demotes its priority to a lower level until a "Replenishment Period" resets the budget.
* **Core Parameters:**
* **Normal Priority ($P_N$):** Active priority when budget remains.
* **Low Priority ($P_L$):** Reduced priority assigned after budget exhaustion.
* **Initial Budget ($C$):** Maximum allowed execution time at $P_N$.
* **Replenishment Period ($T$):** Time window over which the budget resets.


* **Use Case:** Network packet processing or sensor polling routines that need fast execution during normal bursts, but must be throttled if hardware fails and fires continuously.

---

## 5. Minimizing Latency & Jitter

Meeting real-time deadlines requires bounding the time spent during state transitions.

```text
INTERRUPT & DISPATCH TIMELINE
-----------------------------
Hardware Signal ───► Interrupt Latency ───► ISR Execution ───► Scheduling Latency ───► IST Execution
                     └─────────┬─────────┘                    └──────────┬───────────┘
                               │                                         │
                    Disabled Interrupt Windows                Microkernel Context Switch

```

* **Interrupt Latency:** The delay between a physical hardware interrupt arriving at the CPU and the execution of the first instruction in the Interrupt Service Routine (ISR).
* *QNX Strategy:* The microkernel keeps internal disabled-interrupt windows extremely short and bounded, keeping interrupt latency under a few microseconds.


* **Scheduling (Dispatch) Latency:** The delay between the ISR signaling an event (such as a QNX Pulse) and the user-space Interrupt Service Thread (IST) executing its first instruction.
* *QNX Strategy:* Immediate fixed-priority preemption ensures the IST context-switches onto the CPU instantly upon receiving the event.


* **Jitter:** The statistical delta or variability in latency across repeated cycles. Hard RTOS design ensures deterministic, minimal jitter.

### ISR vs. IST (Interrupt Service Thread)

| | ISR (`InterruptAttach`) | IST (`InterruptAttachEvent`) |
| --- | --- | --- |
| Runs in | Kernel context, interrupts may be masked | Normal user thread with a priority |
| Allowed work | Minimal: acknowledge HW, return a `sigevent` | Full driver logic, can block, call any API |
| Effect on latency | Long ISR increases latency for everyone | Scheduled by priority, keeps system deterministic |
| QNX recommendation | Only when absolutely required | **Preferred** approach |

---

## 5.1 Priority Inversion & Priority Inheritance

```text
WITHOUT inheritance                         WITH inheritance (QNX default for mutexes)
-------------------                         ------------------------------------------
Low (L) locks mutex                         Low (L) locks mutex
High (H) wants mutex -> blocks              High (H) wants mutex -> blocks
Medium (M) preempts L  <-- H waits on M!    L is boosted to H's priority
H misses deadline                           L finishes quickly, unlocks -> H runs
```

* **Priority inversion:** a high-priority thread waits for a low-priority one, while a medium-priority thread runs.
* **QNX fix:** mutexes use **priority inheritance** by default, and **message passing** also passes the client's priority to the server thread.
* Famous example: the Mars Pathfinder reset problem (1997) was caused by priority inversion.

---

## 6. Important APIs

| API Function | Role |
| --- | --- |
| `pthread_setschedparam()` | Sets the scheduling policy (`SCHED_FIFO`, `SCHED_RR`, `SCHED_SPORADIC`) and priority of a running thread. |
| `pthread_getschedparam()` | Retrieves active scheduling policy and parameters of a target thread. |
| `pthread_attr_setschedparam()` | Configures scheduling parameters inside a `pthread_attr_t` structure before thread creation. |
| `pthread_attr_setinheritsched()` | Controls whether a child thread inherits its parent's scheduling policy or uses explicit attributes (`PTHREAD_EXPLICIT_SCHED`). |
| `sched_yield()` | Forces the calling thread to surrender the CPU and move to the end of its priority queue. |

---

## 7. Linux vs. QNX Comparison

| Feature | Linux (Standard CFS) | QNX Neutrino |
| --- | --- | --- |
| **Primary Goal** | Maximizing overall throughput and user fairness. | Strict timing determinism and bounded latency. |
| **Scheduler Algorithm** | Completely Fair Scheduler (CFS) via red-black trees. | $O(1)$ Fixed-Priority 256-Array Queue. |
| **Preemption** | Cooperative or voluntary preemption (unless using PREEMPT_RT). | Hard preemptive. Higher priority wins immediately. |
| **Starvation Handling** | Prevents thread starvation by boosting lower-priority tasks. | Allows lower-priority thread starvation if higher-priority threads remain active. |
| **Policy Granularity** | Set per process or task group. | Assigned strictly per individual thread. |

---

## 8. Common Mistakes / Gotchas

* **Busy loop at high priority** (`SCHED_FIFO`) starves every lower-priority thread on that core, including the shell.
* **Forgetting `PTHREAD_EXPLICIT_SCHED`**: attributes set with `pthread_attr_setschedparam()` are ignored if the thread inherits the parent's scheduling.
* **Priority > 63 fails with `EPERM`** for a non-privileged process.
* **Doing heavy work in an ISR** increases interrupt latency for the whole system; use an IST.
* **Using a semaphore instead of a mutex** for locking: semaphores do **not** give priority inheritance.

---

## 9. Interview Questions

<details>
<summary><b>Q1. What is determinism? Is an RTOS just a fast OS?</b></summary>

Determinism means the worst-case response time is known and bounded. An RTOS is about **predictability**, not average speed; a correct answer delivered late is a failure.
</details>

<details>
<summary><b>Q2. Explain the QNX scheduling algorithm.</b></summary>

Priority-based, preemptive, per-thread. 256 priority levels, each with a ready queue. The scheduler runs the first thread from the highest non-empty queue. When a higher-priority thread becomes READY it preempts the running thread immediately.
</details>

<details>
<summary><b>Q3. Difference between SCHED_FIFO and SCHED_RR?</b></summary>

Both are preempted by higher priorities. FIFO runs until it blocks or yields. RR has a timeslice; after it expires the thread goes to the back of its priority queue so equal-priority threads share the CPU.
</details>

<details>
<summary><b>Q4. What is sporadic scheduling and when is it used?</b></summary>

A thread runs at normal priority for a limited budget C within a replenishment period T, then drops to a low priority. Used to limit the CPU consumed by bursty or aperiodic events (e.g., network packets) so they cannot starve other tasks.
</details>

<details>
<summary><b>Q5. What is priority inversion and how does QNX handle it?</b></summary>

A high-priority thread blocks on a resource held by a low-priority thread while a medium-priority thread runs. QNX uses priority inheritance on mutexes and in message passing (the server runs at the client's priority).
</details>

<details>
<summary><b>Q6. Interrupt latency vs. scheduling latency?</b></summary>

Interrupt latency: HW interrupt → first ISR instruction. Scheduling latency: ISR returns an event → first instruction of the thread that handles it. Jitter is the variation of these values.
</details>

<details>
<summary><b>Q7. Why prefer InterruptAttachEvent() over InterruptAttach()?</b></summary>

With `InterruptAttachEvent()` the kernel masks the interrupt and wakes your thread (IST). All the work runs in a normal prioritized thread, so it does not add to kernel interrupt latency and is easier to debug.
</details>

<details>
<summary><b>Q8. Can a low-priority thread starve in QNX? Is that a bug?</b></summary>

Yes, by design. QNX does not boost starving threads like Linux CFS does. Designers must give correct priorities, or use Adaptive Partitioning to guarantee CPU budgets.
</details>

---

## 10. Remember

**Highest READY priority always runs. Policy only breaks ties. Mutex + messages = priority inheritance. Keep ISRs tiny.**


## Code References

* [scheduling_demo (`scheduling_demo.cpp`)](../../src/deterministic_scheduling_latency/scheduling_demo.cpp)