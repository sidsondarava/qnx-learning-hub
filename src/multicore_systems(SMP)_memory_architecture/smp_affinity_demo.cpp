#include <iostream>
#include <thread>
#include <atomic>
#include <vector>
#include <chrono>
#include <pthread.h>
#include <sys/neutrino.h>
#include <sys/syspage.h>
#include <cerrno>
#include <cstring>

// ============================================================================
// 1. CACHE LINE ALIGNMENT & FALSE SHARING PREVENTION
// ============================================================================
// Standard CPU cache line size is typically 64 bytes.
// Using alignas(64) guarantees that data structures for Core 0 and Core 1
// reside in completely separate cache lines, preventing "False Sharing".

struct UnalignedData {
    uint64_t counter{0}; // Shares a 64-byte cache line with adjacent variables!
};

struct alignas(64) CacheAlignedData {
    uint64_t counter{0}; // Occupies its own dedicated 64-byte cache line
};

UnalignedData    g_unaligned_counters[2];
CacheAlignedData g_aligned_counters[2];

std::atomic<bool> g_start_flag{false};

// ============================================================================
// 2. HELPER: BIND THREAD TO CPU CORE (QNX-SPECIFIC)
// ============================================================================
bool set_cpu_affinity(int cpu_id) {
    // QNX uses an integer bitmask (runmask) to represent target CPUs
    unsigned runmask = 0;
    
    // Set the bit corresponding to the desired CPU core index
    RMSK_SET(cpu_id, &runmask);

    // Bind current thread to specified CPU core mask
    int status = pthread_setaffinity_np(pthread_self(), sizeof(runmask), &runmask);
    if (status != 0) {
        std::cerr << "[SMP] Failed to set affinity to CPU " << cpu_id 
                  << ": " << std::strerror(status) << "\n";
        return false;
    }
    return true;
}

// ============================================================================
// 3. THREAD WORKER FUNCTION
// ============================================================================
void worker_task(int cpu_id, bool use_aligned) {
    // Lock this thread to a dedicated CPU core
    if (!set_cpu_affinity(cpu_id)) {
        return;
    }

    std::cout << "[Thread Core " << cpu_id << "] Successfully bound to CPU Core " << cpu_id << "\n";

    // Wait for start signal (Spin-wait)
    while (!g_start_flag.load(std::memory_order_relaxed)) {
        // CPU yield hint
    }

    // Memory Barrier / Fence: Ensures all memory reads/writes across cores
    // are synchronized before starting processing loop
    std::atomic_thread_fence(std::memory_order_acquire);

    // High-frequency write loop to demonstrate cache performance
    constexpr uint64_t ITERATIONS = 50000000ULL;
    if (use_aligned) {
        for (uint64_t i = 0; i < ITERATIONS; ++i) {
            g_aligned_counters[cpu_id].counter++;
        }
    } else {
        for (uint64_t i = 0; i < ITERATIONS; ++i) {
            g_unaligned_counters[cpu_id].counter++;
        }
    }

    // Release fence after execution
    std::atomic_thread_fence(std::memory_order_release);
}

// ============================================================================
// MAIN EXECUTION
// ============================================================================
int main() {
    std::cout << "=== QNX Multicore (SMP) & Cache Architecture Demo ===\n\n";

    // Query available CPU cores in QNX system page
    int num_cpus = _syspage_ptr->num_cpu;
    std::cout << "[SMP] Detected CPU Cores in System: " << num_cpus << "\n\n";

    if (num_cpus < 2) {
        std::cout << "[SMP] Note: Multicore performance benefits require >= 2 CPU cores.\n\n";
    }

    // ------------------------------------------------------------------------
    // TEST 1: Unaligned Data (False Sharing / Cache Line Bouncing)
    // ------------------------------------------------------------------------
    std::cout << "--- Test 1: Running Unaligned Storage (False Sharing) ---\n";
    g_start_flag = false;

    auto start_time = std::chrono::high_resolution_clock::now();

    std::thread t1(worker_task, 0, false); // Runs on Core 0
    std::thread t2(worker_task, (num_cpus > 1) ? 1 : 0, false); // Runs on Core 1

    g_start_flag = true; // Signal threads to begin
    t1.join();
    t2.join();

    auto end_time = std::chrono::high_resolution_clock::now();
    auto unaligned_duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time).count();
    std::cout << "Un-aligned Duration: " << unaligned_duration << " ms\n\n";

    // ------------------------------------------------------------------------
    // TEST 2: Cache-Line Aligned Data (64-Byte Padding)
    // ------------------------------------------------------------------------
    std::cout << "--- Test 2: Running alignas(64) Storage (Cache Isolated) ---\n";
    g_start_flag = false;

    start_time = std::chrono::high_resolution_clock::now();

    std::thread t3(worker_task, 0, true); // Runs on Core 0
    std::thread t4(worker_task, (num_cpus > 1) ? 1 : 0, true); // Runs on Core 1

    g_start_flag = true; // Signal threads to begin
    t3.join();
    t4.join();

    end_time = std::chrono::high_resolution_clock::now();
    auto aligned_duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time).count();
    std::cout << "Aligned Duration: " << aligned_duration << " ms\n\n";

    std::cout << "=== Execution Complete ===\n";
    return 0;
}

/*
 * ============================================================================
 * ARCHITECTURAL EXPLANATION: ALIGNED VS. UNALIGNED MEMORY IN SMP
 * ============================================================================
 * Question: In the aligned structure, can read/write still happen concurrently 
 *           from different threads running on different CPU cores?
 * Answer: YES, absolutely! Both threads run on separate cores and write to 
 *         their respective counter variables at the exact same time.
 *
 * ----------------------------------------------------------------------------
 * 1. UNALIGNED STORAGE (FALSE SHARING / CACHE LINE BOUNCING)
 * ----------------------------------------------------------------------------
 * Even though Thread 0 only writes to g_unaligned_counters[0] and Thread 1 
 * only writes to g_unaligned_counters[1], both variables are 8 bytes each 
 * and reside adjacent in memory. They fit inside the SAME 64-byte L1/L2 cache line.
 *
 *   [                    SINGLE 64-BYTE CACHE LINE                     ]
 *   +--------------------------------+--------------------------------+
 *   | g_unaligned_counters[0] (8B)   | g_unaligned_counters[1] (8B)   | ...
 *   +--------------------------------+--------------------------------+
 *                  ^                                ^
 *            Core 0 Writes                    Core 1 Writes
 *
 * Execution Sequence under MESI Protocol:
 *  a) Core 0 writes to index 0 -> MESI marks Core 1's cache line INVALID (I).
 *  b) Core 1 writes to index 1 -> Cache miss! Core 1 re-fetches line over CPU bus,
 *     then MESI marks Core 0's cache line INVALID (I).
 *  c) Result: The entire 64-byte line bounces back and forth between cores endlessly,
 *     stalling hardware execution pipelines.
 *
 * ----------------------------------------------------------------------------
 * 2. ALIGNED STORAGE (alignas(64) - CACHE ISOLATION)
 * ----------------------------------------------------------------------------
 * Placing alignas(64) forces the compiler to pad memory so each element 
 * occupies its own dedicated 64-byte block.
 *
 *   CACHE LINE 1 (64 Bytes - Core 0)         CACHE LINE 2 (64 Bytes - Core 1)
 *   +---------------------------+            +---------------------------+
 *   | g_aligned_counters[0]     | Padding... | g_aligned_counters[1]     | Padding...
 *   +---------------------------+            +---------------------------+
 *                 ^                                        ^
 *           Core 0 Writes                            Core 1 Writes
 *
 * Execution Sequence:
 *  a) Core 0 writes to Cache Line 1 -> Stays in Core 0 cache in Exclusive/Modified state.
 *  b) Core 1 writes to Cache Line 2 -> Stays in Core 1 cache in Exclusive/Modified state.
 *  c) Result: Neither core invalidates the other's cache line. Both threads 
 *     run at full CPU hardware speed without bus contention!
 * ============================================================================
 */