#include <iostream>
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <cstring>
#include <cerrno>

// Helper function to configure UART termios parameters
bool configure_uart_port(int fd, speed_t baud_rate) {
    struct termios options;

    // 1. Get current port configuration
    if (tcgetattr(fd, &options) != 0) {
        std::cerr << "[UART] Failed to read tcgetattr: " << std::strerror(errno) << "\n";
        return false;
    }

    // 2. Set input and output baud rate (e.g., B115200)
    cfsetispeed(&options, baud_rate);
    cfsetospeed(&options, baud_rate);

    // 3. Control Modes (c_cflag): 8N1 Configuration + Hardware Flow Control
    options.c_cflag |= (CLOCAL | CREAD); // Enable receiver, ignore modem control lines
    options.c_cflag &= ~CSIZE;           // Clear data size bits
    options.c_cflag |= CS8;              // 8 Data Bits
    options.c_cflag &= ~PARENB;          // No Parity bit
    options.c_cflag &= ~CSTOPB;          // 1 Stop Bit
    
    // Enable Hardware Flow Control (RTS/CTS)
    // On QNX / POSIX, IHFLOW and OHFLOW are used for hardware flow control
#ifdef IHFLOW
    options.c_cflag |= (IHFLOW | OHFLOW);
#elif defined(CRTSCTS)
    options.c_cflag |= CRTSCTS;
#endif

    // 4. Raw Input Mode (c_lflag): Disable canonical mode, echo, signals
    options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

    // 5. Raw Output Mode (c_oflag): Disable output post-processing
    options.c_oflag &= ~OPOST;

    // 6. Input Processing (c_iflag): Disable software flow control & translations
    options.c_iflag &= ~(IXON | IXOFF | IXANY); // Disable XON/XOFF
    options.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL);

    // 7. Read Timeout Configuration (VMIN & VTIME)
    // VMIN = 1: read() blocks until at least 1 byte arrives
    // VTIME = 5: 0.5-second timeout inter-character timer (5 deciseconds)
    options.c_cc[VMIN]  = 1;
    options.c_cc[VTIME] = 5;

    // 8. Flush non-transmitted output and non-read input buffers
    tcflush(fd, TCIOFLUSH);

    // 9. Apply settings immediately (TCSANOW)
    if (tcsetattr(fd, TCSANOW, &options) != 0) {
        std::cerr << "[UART] Failed to set tcsetattr: " << std::strerror(errno) << "\n";
        return false;
    }

    return true;
}

int main() {
    const char* uart_dev = "/dev/ser1";

    std::cout << "=== QNX UART Serial Communication Demo ===\n\n";

    // 1. Open UART device node (O_RDWR for bidirectional, O_NOCTTY prevents taking TTY control)
    std::cout << "[UART] Opening device " << uart_dev << "...\n";
    int fd = open(uart_dev, O_RDWR | O_NOCTTY | O_NDELAY);
    if (fd == -1) {
        std::cerr << "[UART] Failed to open " << uart_dev << ": " << std::strerror(errno) << "\n";
        return 1;
    }

    // Clear O_NDELAY flag to restore blocking behavior according to VMIN/VTIME settings
    fcntl(fd, F_SETFL, 0);

    // 2. Configure UART settings (115200 Baud, 8N1, Raw mode)
    if (!configure_uart_port(fd, B115200)) {
        close(fd);
        return 1;
    }
    std::cout << "[UART] Successfully configured 115200 Baud, 8N1, Hardware Flow Control.\n\n";

    // 3. Write Data payload out to TX FIFO
    const char* tx_message = "PING_MCU_READY\r\n";
    ssize_t bytes_written = write(fd, tx_message, std::strlen(tx_message));
    if (bytes_written > 0) {
        std::cout << "[UART TX] Transmitted " << bytes_written << " bytes: " << tx_message;
    } else {
        std::cerr << "[UART TX] Write failed: " << std::strerror(errno) << "\n";
    }

    // 4. Read Response payload from RX FIFO
    char rx_buffer[128] = {0};
    std::cout << "[UART RX] Waiting for incoming payload from " << uart_dev << "...\n";
    
    ssize_t bytes_read = read(fd, rx_buffer, sizeof(rx_buffer) - 1);
    if (bytes_read > 0) {
        rx_buffer[bytes_read] = '\0'; // Null-terminate string
        std::cout << "[UART RX] Received " << bytes_read << " bytes: " << rx_buffer << "\n";
    } else if (bytes_read == 0) {
        std::cout << "[UART RX] Timeout reached (No data arrived within VTIME).\n";
    } else {
        std::cerr << "[UART RX] Read failed: " << std::strerror(errno) << "\n";
    }

    // 5. Clean close
    close(fd);
    std::cout << "\n[UART] Closed serial port handle.\n";
    return 0;
}