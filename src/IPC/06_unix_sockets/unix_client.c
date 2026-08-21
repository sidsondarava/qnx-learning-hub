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
    int client_fd;
    struct sockaddr_un addr;
    char buffer[BUFFER_SIZE];
    const char *msg = "Hello Server from UNIX Domain Socket Client!";

    /* 1. Create UNIX Domain Stream Socket */
    client_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (client_fd == -1) {
        perror("[Client] socket failed");
        exit(EXIT_FAILURE);
    }

    /* 2. Configure Target Address */
    memset(&addr, 0, sizeof(struct sockaddr_un));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    printf("[Client] Connecting to server at '%s'...\n", SOCKET_PATH);

    /* 3. Connect to Server */
    if (connect(client_fd, (struct sockaddr *)&addr, sizeof(struct sockaddr_un)) == -1) {
        perror("[Client] connect failed (Ensure unix_server is running)");
        close(client_fd);
        exit(EXIT_FAILURE);
    }

    /* 4. Transmit Payload */
    printf("[Client] Sending request payload...\n");
    write(client_fd, msg, strlen(msg) + 1);

    /* 5. Read Server Response */
    ssize_t bytes_read = read(client_fd, buffer, sizeof(buffer) - 1);
    if (bytes_read > 0) {
        buffer[bytes_read] = '\0';
        printf("[Client] Server Replied: '%s'\n", buffer);
    }

    /* 6. Close Connection */
    close(client_fd);
    return 0;
}