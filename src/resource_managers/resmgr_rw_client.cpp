#include <iostream>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>

int main() {
    const char* dev_path = "/dev/myresmgr";

    // 1. Open for Read and Write
    int fd = open(dev_path, O_RDWR);
    if (fd == -1) {
        std::cerr << "Failed to open device\n";
        return 1;
    }

    // 2. Read initial hardware state
    char read_buf[128] = {0};
    read(fd, read_buf, sizeof(read_buf) - 1);
    std::cout << "[Client Initial Read]: " << read_buf;

    // 3. Write new command to hardware
    const char* new_cmd = "SET_MODE_HIGH_PERFORMANCE\n";
    std::cout << "[Client Writing]: " << new_cmd;
    write(fd, new_cmd, std::strlen(new_cmd));

    // 4. Read back updated state
    std::memset(read_buf, 0, sizeof(read_buf));
    lseek(fd, 0, SEEK_SET); // Reset offset
    read(fd, read_buf, sizeof(read_buf) - 1);
    std::cout << "[Client Read Back]: " << read_buf;

    close(fd);
    return 0;
}