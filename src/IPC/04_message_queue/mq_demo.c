#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <mqueue.h>
#include <unistd.h>
#include <errno.h>

#define QUEUE_NAME "/qnx_learning_mq"
#define MAX_MSGS   5
#define MSG_SIZE   128

int main(void) {
    mqd_t mqdes;
    struct mq_attr attr;
    char *buffer;
    unsigned int prio;
    ssize_t bytes_read;

    /* 1. Set Queue Attributes */
    attr.mq_flags   = 0;
    attr.mq_maxmsg  = MAX_MSGS; /* Max messages in queue */
    attr.mq_msgsize = MSG_SIZE; /* Max size per message (128 bytes) */
    attr.mq_curmsgs = 0;

    /* Unlink first in case of a dirty exit from a previous run */
    mq_unlink(QUEUE_NAME);

    /* 2. Create and Open POSIX Message Queue */
    mqdes = mq_open(QUEUE_NAME, O_CREAT | O_RDWR, 0666, &attr);
    if (mqdes == (mqd_t)-1) {
        perror("[MQ] mq_open failed");
        exit(EXIT_FAILURE);
    }
    printf("[MQ] Message queue '%s' created successfully.\n", QUEUE_NAME);

    /* 3. Send Low-Priority Message */
    const char *low_prio_msg = "LOG_INFO: Low-priority background task";
    printf("[MQ] Sending message (Priority 1)...\n");
    if (mq_send(mqdes, low_prio_msg, strlen(low_prio_msg) + 1, 1) == -1) {
        perror("[MQ] mq_send failed");
    }

    /* 4. Send High-Priority Message (Preempts low priority in queue) */
    const char *high_prio_msg = "ALARM_CRITICAL: High-priority system event";
    printf("[MQ] Sending message (Priority 10)...\n");
    if (mq_send(mqdes, high_prio_msg, strlen(high_prio_msg) + 1, 10) == -1) {
        perror("[MQ] mq_send failed");
    }

    /* 5. Allocate buffer matching mq_msgsize requirement (MUST be >= attr.mq_msgsize) */
    buffer = (char *)malloc(attr.mq_msgsize);
    if (!buffer) {
        perror("[MQ] malloc failed");
        mq_close(mqdes);
        mq_unlink(QUEUE_NAME);
        exit(EXIT_FAILURE);
    }

    /* 6. Read First Message (Expect Priority 10 message first) */
    bytes_read = mq_receive(mqdes, buffer, attr.mq_msgsize, &prio);
    if (bytes_read >= 0) {
        printf("[MQ] Received (%ld bytes | Prio %u): '%s'\n", bytes_read, prio, buffer);
    } else {
        perror("[MQ] mq_receive failed");
    }

    /* 7. Read Second Message (Expect Priority 1 message second) */
    bytes_read = mq_receive(mqdes, buffer, attr.mq_msgsize, &prio);
    if (bytes_read >= 0) {
        printf("[MQ] Received (%ld bytes | Prio %u): '%s'\n", bytes_read, prio, buffer);
    } else {
        perror("[MQ] mq_receive failed");
    }

    /* 8. Cleanup Resources */
    free(buffer);
    mq_close(mqdes);
    mq_unlink(QUEUE_NAME);
    printf("[MQ] Queue closed and unlinked successfully.\n");

    return 0;
}