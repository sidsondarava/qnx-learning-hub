#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>

#define FIFO_PATH "/tmp/my_qnx_fifo"
#define BUFFER_SIZE 128

void demo_unnamed_pipe(void) {
    int pipefd[2];
    pid_t pid;
    char write_msg[] = "Hello from Parent via Unnamed Pipe!";
    char read_buf[BUFFER_SIZE] = {0};

    printf("\n=== 1. Unnamed Pipe Demo ===\n");

    /* 1. Create unnamed pipe */
    if (pipe(pipefd) == -1) {
        perror("[Pipe] pipe creation failed");
        return;
    }

    /* 2. Fork process hierarchy */
    pid = fork();
    if (pid < 0) {
        perror("[Pipe] fork failed");
        return;
    }

    if (pid == 0) {
        /* --- Child Process (Reader) --- */
        close(pipefd[1]); /* Close unused write end */

        read(pipefd[0], read_buf, sizeof(read_buf));
        printf("[Child] Read from pipe: '%s'\n", read_buf);

        close(pipefd[0]);
        exit(EXIT_SUCCESS);
    } else {
        /* --- Parent Process (Writer) --- */
        close(pipefd[0]); /* Close unused read end */

        printf("[Parent] Writing data to pipe...\n");
        write(pipefd[1], write_msg, strlen(write_msg) + 1);

        close(pipefd[1]);
        wait(NULL); /* Wait for child to exit */
    }
}

void demo_named_pipe_fifo(void) {
    pid_t pid;
    char write_msg[] = "Telemetry payload via FIFO Stream";
    char read_buf[BUFFER_SIZE] = {0};

    printf("\n=== 2. Named Pipe (FIFO) Demo ===\n");

    /* 1. Remove existing node if present */
    unlink(FIFO_PATH);

    /* 2. Create FIFO node in system namespace */
    if (mkfifo(FIFO_PATH, 0666) == -1) {
        perror("[FIFO] mkfifo failed");
        return;
    }
    printf("[FIFO] Created FIFO special file at '%s'\n", FIFO_PATH);

    pid = fork();
    if (pid < 0) {
        perror("[FIFO] fork failed");
        return;
    }

    if (pid == 0) {
        /* --- Reader Process --- */
        int fd = open(FIFO_PATH, O_RDONLY);
        if (fd == -1) {
            perror("[FIFO-Reader] open failed");
            exit(EXIT_FAILURE);
        }

        read(fd, read_buf, sizeof(read_buf));
        printf("[FIFO-Reader] Received: '%s'\n", read_buf);

        close(fd);
        exit(EXIT_SUCCESS);
    } else {
        /* --- Writer Process --- */
        int fd = open(FIFO_PATH, O_WRONLY);
        if (fd == -1) {
            perror("[FIFO-Writer] open failed");
            wait(NULL);
            return;
        }

        printf("[FIFO-Writer] Transmitting data block...\n");
        write(fd, write_msg, strlen(write_msg) + 1);

        close(fd);
        wait(NULL);

        /* Cleanup FIFO special file */
        unlink(FIFO_PATH);
        printf("[FIFO] Cleanup complete.\n");
    }
}

int main(void) {
    demo_unnamed_pipe();
    demo_named_pipe_fifo();
    return 0;
}