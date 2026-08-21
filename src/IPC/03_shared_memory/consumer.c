#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include "shm_common.h"

int main(void) {
    int fd;
    shared_data_t *shm_ptr;

    /* 1. Open existing shared memory object */
    fd = shm_open(SHM_NAME, O_RDWR, 0666);
    if (fd == -1) {
        perror("[Consumer] shm_open failed (Ensure producer is running)");
        return 1;
    }

    /* 2. Map shared memory into caller address space */
    shm_ptr = mmap(NULL, sizeof(shared_data_t), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);

    if (shm_ptr == MAP_FAILED) {
        perror("[Consumer] mmap failed");
        return 1;
    }

    /* 3. Read data using shared mutex lock */
    pthread_mutex_lock(&shm_ptr->mutex);
    printf("[Consumer] Read Sensor Value: %d\n", shm_ptr->sensor_value);
    printf("[Consumer] Read Status Message: '%s'\n", shm_ptr->status_msg);
    pthread_mutex_unlock(&shm_ptr->mutex);

    /* 4. Unmap shared memory pages */
    munmap(shm_ptr, sizeof(shared_data_t));
    return 0;
}