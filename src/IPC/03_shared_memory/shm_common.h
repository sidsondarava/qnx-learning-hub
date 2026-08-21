#ifndef SHM_COMMON_H
#define SHM_COMMON_H

#include <pthread.h>

#define SHM_NAME "/dev/shmem/my_shared_data"

typedef struct {
    pthread_mutex_t mutex;  /* Process-shared mutex */
    int sensor_value;
    char status_msg[64];
} shared_data_t;

#endif