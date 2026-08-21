#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include "shm_common.h"

int main(void) {
    int fd;
    shared_data_t *shm_ptr;
    pthread_mutexattr_t mattr;

    /* 1. Create or open POSIX shared memory object */
    fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
    if (fd == -1) {
        perror("[Producer] shm_open failed");
        return 1;
    }

    /* 2. Set memory region size */
    ftruncate(fd, sizeof(shared_data_t));

    /* 3. Map memory into caller address space */
    shm_ptr = mmap(NULL, sizeof(shared_data_t), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd); /* File descriptor can be closed after mmap */

    if (shm_ptr == MAP_FAILED) {
        perror("[Producer] mmap failed");
        return 1;
    }

    /* 4. Initialize Process-Shared Mutex */
    pthread_mutexattr_init(&mattr);
    pthread_mutexattr_setpshared(&mattr, PTHREAD_PROCESS_SHARED);
    pthread_mutex_init(&shm_ptr->mutex, &mattr);

    /* 5. Write data safely using process-shared mutex */
    pthread_mutex_lock(&shm_ptr->mutex);
    shm_ptr->sensor_value = 100;
    snprintf(shm_ptr->status_msg, sizeof(shm_ptr->status_msg), "SYSTEM_OK");
    pthread_mutex_unlock(&shm_ptr->mutex);

    printf("[Producer] Shared memory initialized. Press ENTER to cleanup...\n");
    getchar();

    /* 6. Cleanup memory and unlink named handle */
    munmap(shm_ptr, sizeof(shared_data_t));
    shm_unlink(SHM_NAME);
    return 0;
}