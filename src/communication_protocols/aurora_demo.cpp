#include <array>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

struct AuroraPacket {
    std::uint32_t magic;
    std::uint32_t frame_id;
    std::uint32_t packet_id;
    std::uint32_t pixel_count;
    std::uint16_t width;
    std::uint16_t height;
    std::vector<std::uint16_t> pixels;
    std::uint32_t crc32;
};

std::uint32_t crc32(const std::uint8_t* data, std::size_t length) {
    std::uint32_t crc = 0xFFFFFFFFu;

    for (std::size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (unsigned int bit = 0; bit < 8; ++bit) {
            crc = (crc & 1u) != 0u
                ? (crc >> 1u) ^ 0xEDB88320u
                : crc >> 1u;
        }
    }

    return crc ^ 0xFFFFFFFFu;
}

std::uint32_t packet_crc(const AuroraPacket& packet) {
    std::array<std::uint8_t, 16> header{};

    const std::uint32_t fields32[] = {
        packet.magic,
        packet.frame_id,
        packet.packet_id,
        packet.pixel_count
    };

    for (std::size_t i = 0; i < fields32.size(); ++i) {
        std::uint32_t value = fields32[i];
        for (unsigned int byte = 0; byte < 4; ++byte) {
            header[i * 4 + byte] = static_cast<std::uint8_t>(value >> (byte * 8));
        }
    }

    std::vector<std::uint8_t> bytes;
    bytes.reserve(header.size() + packet.pixels.size() * 2 + 4);
    bytes.insert(bytes.end(), header.begin(), header.end());

    for (std::uint16_t pixel : packet.pixels) {
        bytes.push_back(static_cast<std::uint8_t>(pixel & 0xFFu));
        bytes.push_back(static_cast<std::uint8_t>((pixel >> 8u) & 0xFFu));
    }

    for (unsigned int byte = 0; byte < 2; ++byte) {
        bytes.push_back(static_cast<std::uint8_t>(packet.width >> (byte * 8)));
    }
    for (unsigned int byte = 0; byte < 2; ++byte) {
        bytes.push_back(static_cast<std::uint8_t>(packet.height >> (byte * 8)));
    }

    return crc32(bytes.data(), bytes.size());
}

void print_stream_word(std::uint64_t word, bool sof, bool eof) {
    std::cout << "[Aurora TX] word=0x" << std::hex << std::setw(16)
              << std::setfill('0') << word
              << " SOF=" << static_cast<int>(sof)
              << " EOF=" << static_cast<int>(eof)
              << std::dec << std::setfill(' ') << '\n';
}

bool validate_packet(const AuroraPacket& packet) {
    constexpr std::uint32_t IMAGING_MAGIC = 0x46504131u;

    if (packet.magic != IMAGING_MAGIC) {
        std::cerr << "[Aurora RX] Invalid application magic.\n";
        return false;
    }

    if (packet.pixel_count != packet.pixels.size()) {
        std::cerr << "[Aurora RX] Pixel count mismatch: header="
                  << packet.pixel_count << " payload=" << packet.pixels.size() << '\n';
        return false;
    }

    if (packet.pixel_count != static_cast<std::uint32_t>(packet.width) * packet.height) {
        std::cerr << "[Aurora RX] Dimensions do not match pixel count.\n";
        return false;
    }

    std::uint32_t calculated_crc = packet_crc(packet);
    if (calculated_crc != packet.crc32) {
        std::cerr << "[Aurora RX] CRC mismatch: calculated=0x"
                  << std::hex << calculated_crc << " received=0x"
                  << packet.crc32 << std::dec << '\n';
        return false;
    }

    return true;
}

int main() {
    constexpr std::uint16_t width = 8;
    constexpr std::uint16_t height = 4;

    std::cout << "=== Aurora Flat-Panel Image Packet Demo ===\n\n";
    std::cout << "[Aurora] Simulating a 1-lane FPGA AXI-Stream image transfer.\n";

    AuroraPacket packet{
        0x46504131u,
        101u,
        0u,
        width * height,
        width,
        height,
        {
            10u, 20u, 30u, 40u, 50u, 60u, 70u, 80u,
            90u, 100u, 110u, 120u, 130u, 140u, 150u, 160u,
            170u, 180u, 190u, 200u, 210u, 220u, 230u, 240u,
            250u, 260u, 270u, 280u, 290u, 300u, 310u, 320u
        },
        0u
    };

    packet.crc32 = packet_crc(packet);

    std::cout << "[Aurora TX] Frame=" << packet.frame_id
              << " size=" << packet.width << "x" << packet.height
              << " pixels=" << packet.pixel_count
              << " crc32=0x" << std::hex << packet.crc32 << std::dec << '\n';

    for (std::size_t offset = 0; offset < packet.pixels.size(); offset += 4) {
        std::uint64_t stream_word = 0;
        for (std::size_t i = 0; i < 4 && offset + i < packet.pixels.size(); ++i) {
            std::uint64_t pixel = packet.pixels[offset + i];
            stream_word |= pixel << (i * 16);
        }

        bool sof = (offset == 0);
        bool eof = (offset + 4 >= packet.pixels.size());
        print_stream_word(stream_word, sof, eof);
    }

    std::cout << "\n[Aurora RX] Receiving the image packet...\n";
    if (validate_packet(packet)) {
        std::cout << "[Aurora RX] Frame " << packet.frame_id
                  << " accepted; " << packet.pixel_count
                  << " pixels are ready for DDR4 or PCIe DMA.\n";
    } else {
        std::cout << "[Aurora RX] Frame rejected; request or discard this frame.\n";
        return 1;
    }

    std::cout << "\n[Aurora] Demo complete. Replace the AXI-Stream simulation with "
                 "FPGA IP status/data interfaces for real hardware.\n";
    return 0;
}
