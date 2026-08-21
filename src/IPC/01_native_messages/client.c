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

int main(int argc, char *argv[]) {
    int coid;
    pid_t server_pid;
    int server_chid;
    request_msg_t req_msg;
    response_msg_t resp_msg;

    if (argc < 3) {
        printf("Usage: %s <Server_PID> <Server_CHID>\n", argv[0]);
        return 1;
    }

    server_pid = atoi(argv[1]);
    server_chid = atoi(argv[2]);

    /* 1. Attach connection to server's channel */
    coid = ConnectAttach(ND_LOCAL_NODE, server_pid, server_chid, _NTO_SIDE_CHANNEL, 0);
    if (coid == -1) {
        perror("[Client] ConnectAttach failed");
        exit(EXIT_FAILURE);
    }

    /* Populate message payload */
    req_msg.message_type = 101;
    snprintf(req_msg.text, sizeof(req_msg.text), "Hello QNX Server!");

    printf("[Client] Sending synchronous message via MsgSend()...\n");

    /* 2. Send message and enter SEND-blocked / REPLY-blocked state */
    if (MsgSend(coid, &req_msg, sizeof(req_msg), &resp_msg, sizeof(resp_msg)) == -1) {
        perror("[Client] MsgSend failed");
    } else {
        printf("[Client] Unblocked! Server Replied: Status=%d, Msg='%s'\n",
               resp_msg.status, resp_msg.ack_text);
    }

    /* 3. Detach connection */
    ConnectDetach(coid);
    return 0;
}