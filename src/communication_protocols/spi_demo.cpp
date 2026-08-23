#include <iostream>
#include <fcntl.h>
#include <unistd.h>
#include <sys/devctl.h>
#include <sys/spi.h>
#include <cstring>
#include <cerrno>

// Helper function to set SPI bus parameters (Clock Rate, Mode, Word Length)
bool configure_spi_device(int fd, uint32_t clock_hz, uint8_t mode) {
    spi_cfg_t cfg;
    std::memset(&cfg, 0, sizeof(cfg));

    // 1. Configure target clock frequency (e.g., 10 MHz)
    cfg.clock_rate = clock_hz;

    // 2. Configure Mode (CPOL & CPHA) and Data Width
    // mode 0: CPOL=0, CPHA=0 | SPI_MODE_8BIT: 8-bit word transfers
    cfg.mode = mode | SPI_MODE_8BIT;

    // 3. Send devctl command to set configuration
    int status = devctl(fd, DCMD_SPI_SET_CONFIG, &cfg, sizeof(cfg), nullptr);
    if (status != EOK) {
        std::cerr << "[SPI] Failed DCMD_SPI_SET_CONFIG: " << std::strerror(status) << "\n";
        return false;
    }

    return true;
}

// Helper function to execute an atomic full-duplex SPI transaction
bool spi_full_duplex_xfer(int fd, const uint8_t* tx_buf, uint8_t* rx_buf, size_t len) {
    // Allocation buffer sized for spi_xfer_t header plus transaction payload
    size_t buf_size = sizeof(spi_xfer_t) + len;
    uint8_t* buffer = new uint8_t[buf_size];
    std::memset(buffer, 0, buf_size);

    spi_xfer_t* xfer = reinterpret_cast<spi_xfer_t*>(buffer);
    xfer->len = len;

    // Copy transmit data into header offset buffer
    std::memcpy(xfer->data, tx_buf, len);

    // Send full-duplex transfer command
    int status = devctl(fd, DCMD_SPI_XFER, buffer, buf_size, nullptr);
    if (status != EOK) {
        std::cerr << "[SPI] Failed DCMD_SPI_XFER: " << std::strerror(status) << "\n";
        delete[] buffer;
        return false;
    }

    // Retrieve full-duplex response bytes sent from slave MISO
    std::memcpy(rx_buf, xfer->data, len);

    delete[] buffer;
    return true;
}

int main() {
    const char* spi_dev = "/dev/spi0";

    std::cout << "=== QNX SPI Protocol Communication Demo ===\n\n";

    // 1. Open SPI character device handle
    std::cout << "[SPI] Opening device " << spi_dev << "...\n";
    int fd = open(spi_dev, O_RDWR);
    if (fd == -1) {
        std::cerr << "[SPI] Failed to open " << spi_dev << ": " << std::strerror(errno) << "\n";
        return 1;
    }

    // 2. Configure SPI: 10 MHz clock, Mode 0 (CPOL=0, CPHA=0)
    constexpr uint32_t CLOCK_RATE_HZ = 10000000; // 10 MHz
    if (!configure_spi_device(fd, CLOCK_RATE_HZ, SPI_MODE_0)) {
        close(fd);
        return 1;
    }
    std::cout << "[SPI] Successfully configured 10 MHz, SPI Mode 0, 8-Bit transfers.\n\n";

    // 3. Prepare Tx Command (e.g., Read Device ID command: 0x9F followed by dummy bytes)
    uint8_t tx_data[4] = {0x9F, 0x00, 0x00, 0x00}; // Command + 3 dummy clock bytes
    uint8_t rx_data[4] = {0};

    std::cout << "[SPI TX] Transmitting Read ID Command: [ 0x9F 0x00 0x00 0x00 ]\n";

    // 4. Perform Full-Duplex Write/Read Exchange
    if (spi_full_duplex_xfer(fd, tx_data, rx_data, sizeof(tx_data))) {
        std::cout << "[SPI RX] Received Response Bytes: [ ";
        for (size_t i = 0; i < sizeof(rx_data); ++i) {
            std::cout << "0x" << std::hex << static_cast<int>(rx_data[i]) << " ";
        }
        std::cout << "]\n";
    }

    // 5. Clean close
    close(fd);
    std::cout << "\n[SPI] Closed SPI device handle.\n";
    return 0;
}