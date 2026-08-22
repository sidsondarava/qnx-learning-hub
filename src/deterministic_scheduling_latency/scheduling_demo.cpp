#include <iostream>
#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#include <cstring>
#include <cerrno>

// Helper function to query and display active thread scheduling metadata
void print_thread_info(const char* thread_name) {
    int policy;
    struct sched_param param;
    
    if (pthread_getschedparam(pthread_self(), &policy, &param) == 0) {
        const char* policy_str = "UNKNOWN";
        if (policy == SCHED_FIFO) policy_str = "SCHED_FIFO";
        else if (policy == SCHED_RR) policy_str = "SCHED_RR";
        else if (policy == SCHED_SPORADIC) policy_str = "SCHED_SPORADIC";
        else if (policy == SCHED_OTHER) policy_str = "SCHED_OTHER";

        std::cout << "[" << thread_name << "] "
                  << "TID: " << pthread_self()
                  << " | Priority: " << param.sched_priority 
                  << " | Policy: " << policy_str << "\n";
    } else {
        std::cerr << "[" << thread_name << "] Failed to read sched parameters: " 
                  << std::strerror(errno) << "\n";
    }
}

// Worker thread callback
void* worker_task(void* arg) {
    const char* task_name = static_cast<const char*>(arg);
    print_thread_info(task_name);
    
    // Simulate real-time periodic execution loop
    for (int i = 1; i <= 3; ++i) {
        std::cout << "[" << task_name << "] Step " << i << " executing...\n";
        usleep(200000); // Sleep for 200ms (relinquishes CPU)
    }
    
    std::cout << "[" << task_name << "] Execution finished.\n";
    return nullptr;
}

int main() {
    pthread_t thread_fifo, thread_rr;
    pthread_attr_t attr;
    struct sched_param param;

    std::cout << "=== QNX Deterministic Scheduling Demo ===\n";
    print_thread_info("Main Thread");

    // 1. Initialize thread attributes structure
    if (pthread_attr_init(&attr) != 0) {
        std::cerr << "pthread_attr_init failed: " << std::strerror(errno) << "\n";
        return 1;
    }

    // 2. Instruct pthread_create to use explicit attributes instead of inheriting parent's
    if (pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED) != 0) {
        std::cerr << "pthread_attr_setinheritsched failed: " << std::strerror(errno) << "\n";
    }

    // 3. Configure SCHED_FIFO Thread (Priority 20)
    pthread_attr_setschedpolicy(&attr, SCHED_FIFO);
    param.sched_priority = 20;
    pthread_attr_setschedparam(&attr, &param);

    std::cout << "\nCreating High-Priority FIFO Thread (Priority 20)...\n";
    if (pthread_create(&thread_fifo, &attr, worker_task, const_cast<char*>("FIFO_Thread_P20")) != 0) {
        std::cerr << "Failed to create FIFO thread: " << std::strerror(errno) << "\n";
    }

    // 4. Configure SCHED_RR Thread (Priority 15)
    pthread_attr_setschedpolicy(&attr, SCHED_RR);
    param.sched_priority = 15;
    pthread_attr_setschedparam(&attr, &param);

    std::cout << "Creating Medium-Priority Round-Robin Thread (Priority 15)...\n";
    if (pthread_create(&thread_rr, &attr, worker_task, const_cast<char*>("RR_Thread_P15")) != 0) {
        std::cerr << "Failed to create RR thread: " << std::strerror(errno) << "\n";
    }

    // 5. Clean up attributes handle
    pthread_attr_destroy(&attr);

    // 6. Synchronize and wait for worker completion
    pthread_join(thread_fifo, nullptr);
    pthread_join(thread_rr, nullptr);

    std::cout << "\nAll real-time tasks completed successfully.\n";
    return 0;
}