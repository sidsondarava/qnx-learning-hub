# Phase 1: QNX Fundamentals – Multicore Systems (SMP) & Memory Architecture

> **In one line:** One `procnto-smp` kernel schedules threads on all cores; use **runmask (affinity)** to pin critical threads, **pad data to 64 bytes** to avoid false sharing, and use **atomics / memory barriers** for correct cross-core visibility.

## Quick Revision

| Concept | Remember |
| :--- | :--- |
| **SMP** | One OS, all cores, shared memory, any thread on any core |
| **AMP** | Separate OS instance per core (e.g., QNX + Linux) |
| **BMP** | QNX: one OS (SMP) but threads **bound** to cores with runmasks |
| **Runmask / affinity** | Bitmask of allowed CPUs; set with `ThreadCtl(_NTO_TCTL_RUNMASK, ...)`, `RMSK_SET()`, or `on -C` |
| **Cache line** | Typically 64 bytes |
| **MESI** | Modified, Exclusive, Shared, Invalid |
| **False sharing** | Different variables, same cache line, different cores → slow. Fix: `alignas(64)` |
| **Memory barrier** | Stops CPU/compiler reordering (`std::atomic`, `atomic_thread_fence`, ARM `dmb`) |
| **SMP priority rule** | Highest-priority READY threads run, one per core |

---

## 1. What are Multicore Systems (SMP) in QNX?

Symmetric Multiprocessing (SMP) allows the QNX microkernel (`procnto-smp`) to manage multiple execution cores on a single chip. In an SMP system, all CPU cores share a single unified physical memory space, and the QNX scheduler can run threads concurrently across any available core.

---

## 2. Why Do We Need It?

Modern automotive, industrial, and medical embedded platforms rely on multicore processors (e.g., ARM Cortex-A72/A78 or x86_64 multi-core SoCs) to scale performance:

* **True Concurrency:** Enables multiple high-priority real-time threads to execute at the *exact same instant* on separate cores.
* **Functional Safety & Isolation:** Critical hardware loops can be isolated to dedicated CPU cores while general software runs elsewhere.
* **System Integration:** Consolidates multiple ECUs (Electronic Control Units) into a single hardware platform running under QNX.

---

## 3. Key Concepts & Mechanisms

### SMP vs. AMP vs. BMP

| Model | How it works | Pros | Cons |
| --- | --- | --- | --- |
| **SMP** (Symmetric) | One QNX kernel manages all cores; scheduler moves threads freely | Simple, automatic load balancing | Thread migration can hurt cache and timing |
| **AMP** (Asymmetric) | Each core runs its own OS instance | Strong separation, can mix OSes | Hard to share resources, manual partitioning |
| **BMP** (Bound) | One QNX kernel (SMP) but threads are locked to cores via runmasks | SMP simplicity + AMP-like predictability | Must plan core assignment manually |

### A. CPU Affinity (`pthread_setaffinity_np`)

* **Mechanism:** Binds a specific thread or process to run **only** on designated CPU cores using a bitmask (`rms_t` / `runmask`).
* **Why Use It?**
* **Hard Isolation:** Ensures a safety-critical thread (e.g., braking control on Core 0) is never interrupted or migrated across cores.
* **Cache Retention:** Prevents the kernel from migrating a thread to a new core, which flushes its warm L1/L2 cache and introduces execution latency.



### B. Cache Coherency & MESI Protocol

* **Mechanism:** Every CPU core has its own ultra-fast L1/L2 cache. To ensure all cores see the exact same value when reading a shared memory address, hardware uses the **MESI Protocol**:
* **`M` - Modified:** Cache line is dirty (modified), present *only* in this core's cache.
* **`E` - Exclusive:** Cache line is clean, present *only* in this core's cache.
* **`S` - Shared:** Cache line is clean, shared across multiple cores' caches.
* **`I` - Invalid:** Cache line is outdated/invalidated and cannot be read.



### C. False Sharing & Cache Line Bouncing

* **Cache Line Bouncing:** Occurs when Core 0 writes to a shared variable, forcing the hardware to mark Core 1's cache line as **Invalid (`I`)**. When Core 1 tries to read it, it misses the cache and fetches it again across the interconnect.
* **False Sharing:** Occurs when two threads on different cores update **completely unrelated variables** that happen to reside within the **same 64-byte cache line**. The hardware constantly invalidates and transfers the entire cache line back and forth between cores, degrading performance.
* **Solution:** Align independent data structures to 64-byte boundaries using `alignas(64)`.

```text
FALSE SHARING SCENARIO (64-Byte Cache Line)
------------------------------------------
[ 64-Byte Cache Line ]
┌───────────────────────────┬───────────────────────────┐
│  Variable A (Thread 0)    │  Variable B (Thread 1)    │
└─────────────┬─────────────┴─────────────┬─────────────┘
              │                           │
        Core 0 Writes               Core 1 Writes
              │                           │
              ▼                           ▼
    Invalidates Core 1          Invalidates Core 0
    (Cache Line Bounces back and forth endlessly!)

```

### D. Memory Barriers (Fences)

* **Mechanism:** Modern CPUs and compilers reorder instructions (Out-of-Order Execution) to optimize pipeline usage. In multicore environments, memory reordering can cause Core 1 to read half-written state from Core 0.
* **Memory Barrier (`std::atomic_thread_fence` / `dmb` on ARM):** Forces the CPU and compiler to flush pending writes to interconnect memory before executing subsequent instructions, enforcing strict memory ordering across cores.

---

## 4. Architectural Selection & Optimization Matrix

| Mechanism | Hardware Level | Primary Role | Performance / Determinism Impact |
| --- | --- | --- | --- |
| **CPU Affinity** | Kernel Scheduler | Locks threads to specific cores. | **Maximizes cache hits**; eliminates migration latency and jitter. |
| **Cache Padding (`alignas(64)`)** | Hardware L1/L2 Cache | Prevents False Sharing. | Eliminates silent CPU interconnect bottlenecks. |
| **Memory Barriers** | CPU Pipeline / Bus | Enforces memory read/write order. | Prevents stale memory reads across cores without full lock overhead. |

---

## 5. Important APIs

| API Function | Role |
| --- | --- |
| `pthread_setaffinity_np()` | Sets the runmask (CPU affinity bitmask) for a specific thread (used in the demo). |
| `pthread_getaffinity_np()` | Retrieves the active runmask for a target thread. |
| `ThreadCtl(_NTO_TCTL_RUNMASK, ...)` | Native QNX call to set the calling thread's runmask. |
| `on -C <cpu> <cmd>` | Shell utility to launch a program bound to a CPU. |
| `RMSK_SET(cpu, &mask)` | Macro to set a specific CPU index bit inside the affinity mask. |
| `std::atomic_thread_fence()` | C++ memory fence API enforcing memory ordering across cores. |

---

## 6. Linux vs. QNX Comparison

| Feature | Linux | QNX Neutrino (`procnto-smp`) |
| --- | --- | --- |
| **API Naming** | `pthread_setaffinity_np` (uses `cpu_set_t`). | `pthread_setaffinity_np` (uses `unsigned int` or `rms_t` runmask). |
| **Default Scheduling** | Load balancer aggressively migrates threads across cores. | Scheduler prioritizes cache locality but permits core migration unless affinity is locked. |
| **Real-Time Core Reservation** | Handled via `isolcpus` kernel boot parameters. | Handled via `pthread_setaffinity_np` or QNX **Adaptive Partitioning** runmasks. |

---

## 7. Common Mistakes / Gotchas

* **"Disabling interrupts protects my data"** – only on the current core. On SMP another core can still access it; use mutexes, spinlocks or atomics.
* **`volatile` is not a synchronization tool** – it does not create memory barriers. Use `std::atomic`.
* **False sharing** in arrays of per-thread counters – pad each element to 64 bytes.
* **Over-pinning** – binding many threads to one core removes load balancing and can cause missed deadlines.
* **Single-core code that "worked"** may break on SMP because two threads now really run at the same time.

---

## 8. Interview Questions

<details>
<summary><b>Q1. What is the difference between SMP, AMP and BMP?</b></summary>

SMP: one OS schedules all cores. AMP: separate OS per core. BMP: one QNX SMP kernel, but threads are bound to specific cores using runmasks, giving AMP-like predictability with SMP simplicity.
</details>

<details>
<summary><b>Q2. What is CPU affinity and why use it in real-time systems?</b></summary>

Affinity (runmask) restricts which cores a thread can run on. It keeps caches warm, avoids migration jitter, and isolates critical work from non-critical load.
</details>

<details>
<summary><b>Q3. What is false sharing and how do you fix it?</b></summary>

Two cores write different variables that sit in the same cache line, so the line keeps bouncing between caches. Fix by aligning/padding each hot variable to its own cache line (`alignas(64)`).
</details>

<details>
<summary><b>Q4. Explain MESI briefly.</b></summary>

A cache coherence protocol with four line states: Modified (dirty, only here), Exclusive (clean, only here), Shared (clean, in many caches), Invalid (stale). A write on one core invalidates the line on others.
</details>

<details>
<summary><b>Q5. Why do we need memory barriers if caches are coherent?</b></summary>

Coherence ensures all cores agree on one location's value, but CPUs and compilers can **reorder** reads/writes to different locations. Barriers (or atomics with acquire/release) enforce the order, e.g., "write data, then set ready flag".
</details>

<details>
<summary><b>Q6. Mutex vs. spinlock on SMP?</b></summary>

A mutex blocks the waiting thread (good for longer critical sections, supports priority inheritance). A spinlock busy-waits (good only for very short sections, e.g., between an ISR and a thread on another core).
</details>

---

## 9. Remember

**Pin critical threads (runmask), pad hot data to 64 bytes, use atomics/barriers – never `volatile` – for cross-core data.**



## Code References

* [smp_affinity_demo(`smp_affinity_demo.cpp`)](../../src/multicore_systems(SMP)_memory_architecture/smp_affinity_demo.cpp)