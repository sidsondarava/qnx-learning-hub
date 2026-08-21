#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/neutrino.h>

#define MY_PULSE_CODE (_PULSE_CODE_MINAVAIL + 1)

typedef struct {
    pid_t pid;
    int chid;
} target_info_t;

void* receiver_thread(void* arg) {
    int chid;
    int rcvid;
    struct _pulse pulse;

    /* 1. Create a channel to receive pulses */
    chid = ChannelCreate(0);
    if (chid == -1) {
        perror("[Receiver] ChannelCreate failed");
        pthread_exit(NULL);
    }

    *(int*)arg = chid;
    printf("[Receiver] Channel created (CHID: %d). Waiting for pulses...\n", chid);

    while (1) {
        /* 2. Block until a message or pulse arrives */
        rcvid = MsgReceive(chid, &pulse, sizeof(pulse), NULL);
        if (rcvid == -1) {
            perror("[Receiver] MsgReceive failed");
            break;
        }

        /* rcvid == 0 strictly denotes a QNX Pulse */
        if (rcvid == 0) {
            if (pulse.code == MY_PULSE_CODE) {
                printf("[Receiver] Pulse received! Code: %d | 32-bit Payload: 0x%X (%d)\n",
                       pulse.code, pulse.value.sival_int, pulse.value.sival_int);
                break; /* Exit loop after receiving pulse */
            } else if (pulse.code == _PULSE_CODE_COIDDEATH) {
                printf("[Receiver] Notification: Connection died.\n");
            }
        }
    }

    ChannelDestroy(chid);
    pthread_exit(NULL);
}

void* sender_thread(void* arg) {
    target_info_t* target = (target_info_t*)arg;
    int coid;
    int payload = 0x12345678;

    /* Allow receiver thread time to create channel */
    sleep(1);

    /* 3. Attach connection to receiver's channel */
    coid = ConnectAttach(ND_LOCAL_NODE, target->pid, target->chid, _NTO_SIDE_CHANNEL, 0);
    if (coid == -1) {
        perror("[Sender] ConnectAttach failed");
        pthread_exit(NULL);
    }

    printf("[Sender] Transmitting asynchronous pulse via MsgSendPulse()...\n");

    /* 4. Send non-blocking pulse */
    if (MsgSendPulse(coid, SIGEV_PULSE_PRIO_INHERIT, MY_PULSE_CODE, payload) == -1) {
        perror("[Sender] MsgSendPulse failed");
    } else {
        printf("[Sender] Pulse sent successfully. Sender thread never blocked.\n");
    }

    ConnectDetach(coid);
    pthread_exit(NULL);
}

int main(void) {
    pthread_t r_tid, s_tid;
    int chid = -1;
    target_info_t info;

    pthread_create(&r_tid, NULL, receiver_thread, &chid);
    while (chid == -1) usleep(10000); /* Wait for CHID initialization */

    info.pid = getpid();
    info.chid = chid;

    pthread_create(&s_tid, NULL, sender_thread, &info);

    pthread_join(s_tid, NULL);
    pthread_join(r_tid, NULL);

    return 0;
}