#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>

#define SOCKET_PATH "/tmp/qnx_unix_demo.sock"
#define BUFFER_SIZE 128

int main(void) {
    int server_fd, client_fd;
    struct sockaddr_un addr;
    char buffer[BUFFER_SIZE];
    ssize_t bytes_read;

    /* 1. Create UNIX Domain Stream Socket */
    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("[Server] socket failed");
        exit(EXIT_FAILURE);
    }

    /* Unlink lingering socket file from previous execution */
    unlink(SOCKET_PATH);

    /* 2. Bind Socket to Filesystem Path */
    memset(&addr, 0, sizeof(struct sockaddr_un));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(struct sockaddr_un)) == -1) {
        perror("[Server] bind failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    /* 3. Listen for Incoming Connections */
    if (listen(server_fd, 5) == -1) {
        perror("[Server] listen failed");
        close(server_fd);
        unlink(SOCKET_PATH);
        exit(EXIT_FAILURE);
    }

    printf("[Server] Listening on UNIX socket '%s'...\n", SOCKET_PATH);

    /* 4. Accept Client Connection (Blocks) */
    client_fd = accept(server_fd, NULL, NULL);
    if (client_fd == -1) {
        perror("[Server] accept failed");
        close(server_fd);
        unlink(SOCKET_PATH);
        exit(EXIT_FAILURE);
    }

    printf("[Server] Client connected successfully.\n");

    /* 5. Read Request from Client */
    bytes_read = read(client_fd, buffer, sizeof(buffer) - 1);
    if (bytes_read > 0) {
        buffer[bytes_read] = '\0';
        printf("[Server] Received payload: '%s'\n", buffer);

        /* 6. Send Response Back (Full-Duplex) */
        const char *response = "SUCCESS: Processed via UNIX Domain Socket";
        write(client_fd, response, strlen(response) + 1);
    }

    /* 7. Cleanup Resources */
    close(client_fd);
    close(server_fd);
    unlink(SOCKET_PATH);
    printf("[Server] Connection closed and socket file cleaned up.\n");

    return 0;
}