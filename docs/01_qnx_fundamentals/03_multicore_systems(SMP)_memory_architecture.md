# Phase 1: QNX Fundamentals – Multicore Systems (SMP) & Memory Architecture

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
| `pthread_setaffinity_np()` | Sets the runmask (CPU affinity bitmask) for a specific thread in QNX. |
| `pthread_getaffinity_np()` | Retrieves the active runmask for a target thread. |
| `RMSK_SET(cpu, &mask)` | Macro to set a specific CPU index bit inside the affinity mask. |
| `std::atomic_thread_fence()` | C++ memory fence API enforcing memory ordering across cores. |

---

## 6. Linux vs. QNX Comparison

| Feature | Linux | QNX Neutrino (`procnto-smp`) |
| --- | --- | --- |
| **API Naming** | `pthread_setaffinity_np` (uses `cpu_set_t`). | `pthread_setaffinity_np` (uses `unsigned int` or `rms_t` runmask). |
| **Default Scheduling** | Load balancer aggressively migrates threads across cores. | Scheduler prioritizes cache locality but permits core migration unless affinity is locked. |
| **Real-Time Core Reservation** | Handled via `isolcpus` kernel boot parameters. | Handled via `pthread_setaffinity_np` or QNX **Adaptive Partitioning** runmasks. |



## Code References

* [Resource Manager Server (`resmgr_rw_server.cpp`)](../../src/multicore_systems(SMP)_memory_architecture/smp_affinity_demo.cpp)