#include <iostream>
#include <fcntl.h>
#include <unistd.h>
#include <sys/devctl.h>
#include <sys/i2c.h>
#include <cstring>
#include <cerrno>

// Helper function to set the active I2C target slave address
bool set_i2c_slave_addr(int fd, uint32_t slave_addr) {
    // Set 7-bit slave address on the channel
    int status = devctl(fd, DCMD_I2C_SET_SLAVE_ADDR, &slave_addr, sizeof(slave_addr), nullptr);
    if (status != EOK) {
        std::cerr << "[I2C] Failed DCMD_I2C_SET_SLAVE_ADDR: " << std::strerror(status) << "\n";
        return false;
    }
    return true;
}

// Helper function to execute an atomic write-then-read register transaction
// (e.g., Send 1-byte register address on SDA, repeated START, then read N bytes payload)
bool i2c_read_register(int fd, uint32_t slave_addr, uint8_t reg_addr, uint8_t* rx_buf, size_t rx_len) {
    // Buffer sized for i2c_sendrecv_t header plus send/receive payload
    size_t send_len = 1; // 1 byte register offset
    size_t total_buf_size = sizeof(i2c_sendrecv_t) + send_len + rx_len;
    
    uint8_t* buffer = new uint8_t[total_buf_size];
    std::memset(buffer, 0, total_buf_size);

    i2c_sendrecv_t* msg = reinterpret_cast<i2c_sendrecv_t*>(buffer);
    
    // Configure transfer header
    msg->slave.addr = slave_addr;
    msg->slave.fmt = I2C_FMT_7BIT; // 7-bit addressing mode
    msg->send_len = send_len;
    msg->recv_len = rx_len;
    msg->stop = 1; // Send STOP condition upon completion

    // Copy register address into send data segment
    msg->send_data[0] = reg_addr;

    // Send atomic combined transaction command
    int status = devctl(fd, DCMD_I2C_SENDRECV, buffer, total_buf_size, nullptr);
    if (status != EOK) {
        std::cerr << "[I2C] Failed DCMD_I2C_SENDRECV: " << std::strerror(status) << "\n";
        delete[] buffer;
        return false;
    }

    // Retrieve payload bytes placed right after send_data inside output struct
    uint8_t* recv_ptr = msg->send_data + send_len;
    std::memcpy(rx_buf, recv_ptr, rx_len);

    delete[] buffer;
    return true;
}

int main() {
    const char* i2c_dev = "/dev/i2c0";
    constexpr uint32_t SENSOR_I2C_ADDR = 0x68; // Example: MPU6050 / DS3231 address
    constexpr uint8_t  WHO_AM_I_REG    = 0x75; // Register offset to query

    std::cout << "=== QNX I2C Protocol Communication Demo ===\n\n";

    // 1. Open I2C character device handle
    std::cout << "[I2C] Opening device " << i2c_dev << "...\n";
    int fd = open(i2c_dev, O_RDWR);
    if (fd == -1) {
        std::cerr << "[I2C] Failed to open " << i2c_dev << ": " << std::strerror(errno) << "\n";
        return 1;
    }

    // 2. Set target slave device address
    if (!set_i2c_slave_addr(fd, SENSOR_I2C_ADDR)) {
        close(fd);
        return 1;
    }
    std::cout << "[I2C] Target slave address set to 0x" << std::hex << SENSOR_I2C_ADDR << std::dec << "\n\n";

    // 3. Read 1 byte from WHO_AM_I register (0x75)
    uint8_t chip_id = 0;
    std::cout << "[I2C TX] Requesting register offset 0x" << std::hex << static_cast<int>(WHO_AM_I_REG) << std::dec << "...\n";

    if (i2c_read_register(fd, SENSOR_I2C_ADDR, WHO_AM_I_REG, &chip_id, 1)) {
        std::cout << "[I2C RX] Successfully read Chip ID: 0x" 
                  << std::hex << static_cast<int>(chip_id) << std::dec << "\n";
    }

    // 4. Clean close
    close(fd);
    std::cout << "\n[I2C] Closed I2C device handle.\n";
    return 0;
}