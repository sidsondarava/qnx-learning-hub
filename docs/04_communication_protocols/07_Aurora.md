# Communication Protocols: Aurora

## 1. What is Aurora?

**Aurora** is a lightweight, high-speed serial communication protocol used to transfer data between devices over serial lanes. It is commonly implemented in FPGA hardware and can carry data over copper or optical fiber.

Aurora transfers application data as packets or continuous streams. It is not a network protocol like Ethernet, and it does not provide device addressing or a standard application payload format.

## 2. Why Do We Need It?

Aurora is useful when a system needs:

* **High-speed point-to-point data transfer**
* **Low protocol overhead**
* **One or multiple high-speed serial lanes**
* **Reliable transfer over optical fiber**
* **Direct FPGA-to-FPGA or sensor-to-FPGA streaming**

It is commonly used for video, imaging, sensor data, and high-throughput FPGA interfaces.

---

## 3. Key Concepts

```text
SENDER                                      RECEIVER
  |
  +-- Aurora Lane(s) --+-- Optical Fiber --+-- FPGA
```

* **Lane:** One serialized high-speed communication channel.
* **Channel:** A complete Aurora link, which may use one or several lanes.
* **Link Training:** The sender and receiver synchronize and verify the serial link before data transfer.
* **Data Stream:** Continuous application data carried by the Aurora link.
* **Packet:** Application-defined data with a header and optional integrity check.

### A. Streams and Packets

Aurora mainly transports bytes or words, not pixel-specific application records. The FPGA designer decides the image packet format. A practical detector frame packet can contain:

```text
IMAGE FRAME PACKET
------------------
[ Magic ] [ Frame ID ] [ Packet ID ] [ Pixel Count ]
[ Width ] [ Height ] [ Pixel Format ] [ Payload Bytes ]
[ CRC32 ]
```

Useful application-level boundary signals are:

* **SOF:** Start of frame.
* **EOF:** End of frame.
* **VALID:** The current data sample contains usable payload.
* **READY:** The receiver can accept the next sample.
* **BACKPRESSURE:** The sender must stop or slow down until the receiver is ready.

### B. 8B/10B and 64B/66B Encoding

| Property | Aurora 8B/10B | Aurora 64B/66B |
| --- | --- | --- |
| Payload unit | 8 data bits | 64 data bits |
| Line coding | 10-bit codeword | 2 sync bits + 64-bit block |
| Encoding overhead | 20 percent | Approx. 3 percent |
| Typical use | Lower-rate or legacy links | High-bandwidth image links |
| Disparity handling | Required | No 8B/10B running disparity |

Encoding is implemented by the Aurora hardware and does not normally need to be performed by QNX application software.

### C. Line Rate, Lane Count, and Bandwidth

The image transfer requirement is related to the payload rate, not the raw line rate:

$$
R_{payload} = R_{line} \times N_{lanes} \times \eta
$$

where $N_{lanes}$ is the lane count and $\eta$ is the effective payload efficiency after protocol and encoding overhead. A 3.125 Gbps, 4-lane Aurora 64B/66B link has an approximate raw link rate of 12.5 Gbps before application overhead.

Example detector transfer estimate:

```text
Image width:       2048 pixels
Image height:      2048 pixels
Pixel size:        16 bits/pixel
Uncompressed size: 8 MB per frame
Frame rate:        30 fps
Payload bandwidth: 8 MB * 30 = 240 MB/s ~ 1.92 Gbps
```

The detector link should include margin for framing, packet headers, flow control, and protocol overhead.

### D. Flow Control and Errors

Aurora hardware reports link status and lane health. The application should discard incomplete frames after a link loss or overflow and wait for a fresh SOF marker. An application CRC can detect corrupted image payloads.

---

## 4. Flat-Panel Detector Example

An imaging flat-panel detector can send high-resolution image data over optical fiber to an FPGA:

```text
Flat-Panel Detector --> Aurora TX --> Optical Fiber --> Aurora RX --> FPGA
                                                                  |
                                                                  v
                                                             DDR4 / Display
```

The detector readout sends image pixels as an Aurora stream. The FPGA identifies frame boundaries, validates the data, and stores or processes the image. Aurora is suitable here because the frame data rate is too high for SPI, I2C, UART, or CAN.

## 5. Advantages and Limitations

| Advantages | Limitations |
| --- | --- |
| Very high data bandwidth | Requires FPGA serial transceiver hardware |
| Low link-layer overhead | Point-to-point rather than multi-node |
| Works over optical fiber | Lane and clock settings require hardware configuration |
| Supports multiple lanes | Application packet format must be designed separately |
| Suitable for streaming image data | Not a general-purpose network protocol |

## 6. QNX Consideration

Aurora itself is usually implemented inside FPGA hardware. QNX applications interact with the FPGA through PCIe, shared memory, DMA, or a vendor-specific device node:

```text
QNX Application --> FPGA Driver --> FPGA Image Buffers --> Aurora Link
```

The exact QNX interface depends on the FPGA board and application design.

## Code Reference

* [Aurora image frame demo (`aurora_demo.cpp`)](../../src/communication_protocols/aurora_demo.cpp)
