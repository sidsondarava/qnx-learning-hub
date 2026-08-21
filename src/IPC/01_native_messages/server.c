#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <sys/neutrino.h>

typedef struct {
    int message_type;
    char text[64];
} request_msg_t;

typedef struct {
    int status;
    char ack_text[64];
} response_msg_t;

int main(void) {
    int chid;
    int rcvid;
    request_msg_t req_msg;
    response_msg_t resp_msg;

    /* 1. Create a channel for clients to attach to */
    chid = ChannelCreate(0);
    if (chid == -1) {
        perror("[Server] ChannelCreate failed");
        exit(EXIT_FAILURE);
    }

    printf("[Server] Channel created successfully with CHID: %d\n", chid);
    printf("[Server] Waiting for client messages (PID: %d)...\n", getpid());

    while (1) {
        /* 2. Block until a message or pulse arrives */
        rcvid = MsgReceive(chid, &req_msg, sizeof(req_msg), NULL);
        if (rcvid == -1) {
            perror("[Server] MsgReceive failed");
            break;
        }

        /* rcvid > 0 indicates a synchronous native message */
        if (rcvid > 0) {
            printf("[Server] Received payload from client (rcvid: %d)\n", rcvid);
            printf("[Server] Message Type: %d | Data: '%s'\n", req_msg.message_type, req_msg.text);

            /* Prepare response payload */
            resp_msg.status = 0;
            snprintf(resp_msg.ack_text, sizeof(resp_msg.ack_text), "SUCCESS: Request processed");

            /* 3. Reply to client and unblock it (Zero-copy transfer) */
            if (MsgReply(rcvid, 0, &resp_msg, sizeof(resp_msg)) == -1) {
                perror("[Server] MsgReply failed");
            } else {
                printf("[Server] Sent reply to client successfully.\n");
            }
            break; /* Exit loop for demonstration purposes */
        }
    }

    /* Destroy the channel before exiting */
    ChannelDestroy(chid);
    return 0;
}