#include <iostream>
#include <fcntl.h>
#include <unistd.h>
#include <sys/devctl.h>
#include <sys/can_dcmd.h>
#include <cstring>
#include <cerrno>

// Helper function to set CAN bus bitrate (e.g., 500 kbps)
bool set_can_bitrate(int fd, uint32_t bitrate_bps) {
    can_devctl_bitrate_t bitrate_cfg;
    std::memset(&bitrate_cfg, 0, sizeof(bitrate_cfg));

    bitrate_cfg.bitrate = bitrate_bps;

    // Send devctl command to configure bus bitrate
    int status = devctl(fd, DCMD_CAN_SET_BITRATE, &bitrate_cfg, sizeof(bitrate_cfg), nullptr);
    if (status != EOK) {
        std::cerr << "[CAN] Failed DCMD_CAN_SET_BITRATE: " << std::strerror(status) << "\n";
        return false;
    }
    return true;
}

// Helper function to set message ID acceptance filter
bool set_can_filter(int fd, uint32_t message_id, uint32_t id_mask) {
    can_devctl_filter_t filter_cfg;
    std::memset(&filter_cfg, 0, sizeof(filter_cfg));

    filter_cfg.mid = message_id; // Target Message Identifier (e.g., 0x123)
    filter_cfg.mask = id_mask;   // Bitmask (e.g., 0x7FF for exact 11-bit match)
    filter_cfg.mode = CAN_DEVCTL_FILTER_STD; // Standard 11-bit CAN frame

    int status = devctl(fd, DCMD_CAN_SET_FILTER, &filter_cfg, sizeof(filter_cfg), nullptr);
    if (status != EOK) {
        std::cerr << "[CAN] Failed DCMD_CAN_SET_FILTER: " << std::strerror(status) << "\n";
        return false;
    }
    return true;
}

// Helper function to transmit a CAN frame
bool send_can_frame(int fd, uint32_t can_id, const uint8_t* payload, uint8_t dlc) {
    CAN_MSG_T msg;
    std::memset(&msg, 0, sizeof(msg));

    msg.mid = can_id;                            // 11-bit Standard Message ID
    msg.dlc = (dlc > 8) ? 8 : dlc;               // Data Length Code (max 8 bytes for CAN 2.0)
    std::memcpy(msg.data, payload, msg.dlc);

    // Send CAN transmit command
    int status = devctl(fd, DCMD_CAN_WRITE, &msg, sizeof(msg), nullptr);
    if (status != EOK) {
        std::cerr << "[CAN] Transmit failed (DCMD_CAN_WRITE): " << std::strerror(status) << "\n";
        return false;
    }
    return true;
}

// Helper function to read/poll an incoming CAN frame
bool receive_can_frame(int fd, CAN_MSG_T& rx_msg) {
    std::memset(&rx_msg, 0, sizeof(rx_msg));

    // Poll/Read CAN frame command
    int status = devctl(fd, DCMD_CAN_READ, &rx_msg, sizeof(rx_msg), nullptr);
    if (status != EOK) {
        std::cerr << "[CAN] Receive failed (DCMD_CAN_READ): " << std::strerror(status) << "\n";
        return false;
    }
    return true;
}

int main() {
    const char* can_dev = "/dev/can1";

    std::cout << "=== QNX CAN Protocol Communication Demo ===\n\n";

    // 1. Open CAN character device handle
    std::cout << "[CAN] Opening device " << can_dev << "...\n";
    int fd = open(can_dev, O_RDWR);
    if (fd == -1) {
        std::cerr << "[CAN] Failed to open " << can_dev << ": " << std::strerror(errno) << "\n";
        return 1;
    }

    // 2. Configure CAN bitrate to 500 kbps
    constexpr uint32_t CAN_BITRATE_500K = 500000;
    if (!set_can_bitrate(fd, CAN_BITRATE_500K)) {
        close(fd);
        return 1;
    }
    std::cout << "[CAN] Bus bitrate successfully configured to 500 kbps.\n";

    // 3. Configure Acceptance Filter for Message ID 0x123
    constexpr uint32_t TARGET_CAN_ID = 0x123;
    if (!set_can_filter(fd, TARGET_CAN_ID, 0x7FF)) {
        close(fd);
        return 1;
    }
    std::cout << "[CAN] Acceptance filter set for Standard ID: 0x" 
              << std::hex << TARGET_CAN_ID << std::dec << "\n\n";

    // 4. Transmit CAN Frame
    uint8_t tx_payload[8] = {0x01, 0xA2, 0x03, 0x04, 0x55, 0xAA, 0x07, 0x08};
    std::cout << "[CAN TX] Sending frame | ID: 0x" << std::hex << TARGET_CAN_ID 
              << " | DLC: 8 | Data: [ ";
    for (int i = 0; i < 8; ++i) {
        std::cout << "0x" << static_cast<int>(tx_payload[i]) << " ";
    }
    std::cout << "]\n";

    if (send_can_frame(fd, TARGET_CAN_ID, tx_payload, sizeof(tx_payload))) {
        std::cout << "[CAN TX] Frame successfully queued to CAN TX Mailbox.\n\n";
    }

    // 5. Read/Poll Incoming CAN Frame
    std::cout << "[CAN RX] Waiting to receive incoming CAN message on " << can_dev << "...\n";
    CAN_MSG_T rx_msg;
    if (receive_can_frame(fd, rx_msg)) {
        std::cout << "[CAN RX] Received Frame | ID: 0x" << std::hex << rx_msg.mid 
                  << " | DLC: " << static_cast<int>(rx_msg.dlc) << " | Data: [ ";
        for (int i = 0; i < rx_msg.dlc; ++i) {
            std::cout << "0x" << static_cast<int>(rx_msg.data[i]) << " ";
        }
        std::cout << "]\n";
    }

    // 6. Clean close
    close(fd);
    std::cout << "\n[CAN] Closed CAN device handle.\n";
    return 0;
}