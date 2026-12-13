# Master Summary: Embedded Communication Protocols

## 1-Minute Revision

| Protocol | Remember in one line |
| :--- | :--- |
| **UART** | 2 wires, no clock, same baud both sides, 8N1 = 10 bits/byte |
| **RS-232** | UART at ±12 V inverted levels, ~15 m, DB9 pins 2/3/5 |
| **SPI** | 4 wires, master clock, full duplex, CS per slave, fastest, no ACK |
| **I2C** | 2 wires + pull-ups, 7-bit address, ACK per byte, 100/400 kHz |
| **CAN** | Differential, 120 Ω both ends, lowest ID wins, 8 B (FD 64 B) |
| **Aurora** | FPGA multi-Gbps serial lanes, point-to-point, app defines packets |

| Question | Answer |
| :--- | :--- |
| Synchronous (has clock line)? | SPI, I2C |
| Full duplex? | UART, RS-232, SPI |
| Has addressing? | I2C (address), CAN (message ID) |
| Has built-in ACK? | I2C, CAN |
| Differential? | CAN, RS-485/422, Aurora (high-speed serial) |
| Multi-master? | I2C, CAN |
| Longest distance? | CAN / RS-485 (hundreds of m to 1 km) |
| Fastest? | Aurora (Gbps) > SPI (tens of MHz) |
| QNX access? | All via resource managers: `open()` + `read`/`write` + `devctl()` (`termios` for serial) |

## 1. Executive Protocol Overview

Embedded systems rely on serial protocols to move data across hardware interfaces. Choosing the correct protocol depends on **speed**, **distance**, **topology**, **pin count**, and **real-time determinism**.

```text
                        EMBEDDED PROTOCOL TAXONOMY
                                     │
         ┌───────────────────────────┼───────────────────────────┐
         ▼                           ▼                           ▼
  [ POINT-TO-POINT ]          [ BOARD-LEVEL BUS ]         [ DIFFERENTIAL NETWORK ]
  • UART (Asynchronous)       • SPI (High-Speed Synchronous) • CAN / CAN FD (Broadcast)
  • RS-232 (High Voltage)     • I2C (Low-Speed Open-Drain)   • RS-485 (Differential Serial)
  • Aurora (FPGA Optical Link)

```

---

## 2. High-Level Protocol Comparison Matrix

| Attribute | UART | RS-232 | SPI | I2C | CAN 2.0 / CAN FD | Aurora |
| --- | --- | --- | --- | --- | --- | --- |
| **Clocking** | Asynchronous | Asynchronous | Synchronous | Synchronous | Asynchronous | Embedded transceiver clock recovery |
| **Duplex Mode** | Full Duplex | Full Duplex | Full Duplex | Half Duplex | Half Duplex | Simplex or full duplex |
| **Topology** | Point-to-Point (2 Nodes) | Point-to-Point (2 Nodes) | Master-Slave (4+ wires) | Multi-Master / Multi-Slave | Multi-Master Broadcast | Point-to-point FPGA link |
| **Wire Count** | 2 (TX, RX) + GND | 3 (TX, RX, GND) up to 9 | 4 + $N$ CS lines | 2 (SDA, SCL) + GND | 2 (CAN_H, CAN_L) | 1 or more optical lanes |
| **Signal Type** | Single-Ended (TTL/CMOS) | Single-Ended (Bipolar Voltage) | Single-Ended (CMOS) | Open-Drain (Pull-Ups) | Differential Voltage | Optical serial / GT differential fabric |
| **Typical Speed** | 115.2 kbps – 3 Mbps | 19.2 kbps – 115.2 kbps | 10 Mbps – 100+ Mbps | 100 kbps – 3.4 Mbps | 1 Mbps (FD: 5–8 Mbps) | Multi-Gbps per lane |
| **Max Distance** | PCB-level (< 1 meter) | ~15 meters (50 feet) | PCB-level (< 30 cm) | PCB-level (< 1 meter) | 40m @ 1Mbps (1km @ 50kbps) | Fiber link distance (module-dependent) |
| **Addressing** | None | None | Hardware Chip Select (CS) | 7-bit / 10-bit In-Band ID | 11-bit / 29-bit Message ID | Application packet-defined |
| **Error Checking** | Parity bit (Optional) | Parity bit (Optional) | None (Hardware shift) | In-Band ACK / NACK bit | 15-bit / 21-bit CRC + ACK | 8B/10B or 64B/66B + optional application CRC |
| **QNX Driver** | `devc-ser8250` | `devc-ser8250` | BSP SPI driver | BSP I2C driver | `dev-can-*` | Board/FPGA vendor resource manager |
| **QNX Node** | `/dev/ser1` | `/dev/ser1` | `/dev/spi0` | `/dev/i2c0` | `/dev/can1` | Board-specific, e.g. `/dev/fpga0` |

---

## 3. Core Protocol Summaries & Mental Models

### A. UART (Universal Asynchronous Receiver-Transmitter)

* **Mental Model:** **Two people typing on separate walkie-talkies at a pre-agreed speed.**
* **Core Characteristic:** No shared clock line. Both ends must be hardcoded to the exact same **Baud Rate**.
* **Framing Structure:** **8N1** (Start Bit `0`, 8 Data Bits LSB-first, No Parity, Stop Bit `1`).
* **Interrupt Logic:**
* **RX Interrupt:** Triggers when the RX FIFO reaches its watermark or when the line becomes idle (RX Timeout).
* **TX Interrupt:** Triggers when the TX FIFO drains below its low watermark, asking the CPU for more data.



---

### B. RS-232 (Recommended Standard 232)

* **Mental Model:** **UART logic amplified with negative/positive high-voltage muscles for long cables.**
* **Core Characteristic:** Converts digital 0V/3.3V TTL UART logic into bipolar physical signals (**Logic 1 = -12V**, **Logic 0 = +12V**).
* **Physical Limits:** Standardized up to 15 meters at 19.2 kbps, limited by 2500 pF cable capacitance.
* **Pinouts (DB9 DTE):** Pin 2 (RXD), Pin 3 (TXD), Pin 5 (GND), Pin 7 (RTS), Pin 8 (CTS).
* **Null Modem:** Requires crossing TXD-to-RXD and RTS-to-CTS when connecting two DTE host devices directly.

---

### C. SPI (Serial Peripheral Interface)

* **Mental Model:** **A master-controlled high-speed mechanical conveyor belt linking shift registers.**
* **Core Characteristic:** Extremely fast, simple, hardware-level shift register byte swap.
* **4-Wire Topology:**
* **SCLK:** Serial Clock (pulsed strictly by Master).
* **MOSI:** Master Out Slave In.
* **MISO:** Master In Slave Out.
* **CS / SS:** Chip Select (driven LOW by Master to activate target slave).


* **Clock Modes:** Defined by **CPOL** (Clock Polarity) and **CPHA** (Clock Phase) combinations (Modes 0–3).

---

### D. I2C (Inter-Integrated Circuit)

* **Mental Model:** **A single room (bus) where people talk one at a time by shouting unique name tags.**
* **Core Characteristic:** Shared 2-wire open-drain bus (**SCL** and **SDA**) requiring external **pull-up resistors**.
* **Framing Sequence:** `[START]` $\rightarrow$ `[7-bit Address + R/W]` $\rightarrow$ `[ACK/NACK]` $\rightarrow$ `[Data]` $\rightarrow$ `[ACK/NACK]` $\rightarrow$ `[STOP]`.
* **Key Advantages:** Connects dozens of sensors/PMICs using only 2 PCB traces without separate Chip Select lines.

---

### E. CAN (Controller Area Network)

* **Mental Model:** **An organized town-hall meeting where everyone broadcasts messages with priority tags, and lowest ID wins the floor without interruption.**
* **Core Characteristic:** Differential signaling (**CAN_H** & **CAN_L** terminated with $120\,\Omega$) with **bitwise non-destructive arbitration**.
* **Key Concept:** **Lower Message Identifier = Higher Priority** (ID `0x001` overrides ID `0x7FF`).
* **CAN vs. CAN FD:** CAN 2.0 carries up to 8 bytes at 1 Mbps; CAN FD carries up to 64 bytes at speeds up to 5–8 Mbps.

---

### F. Aurora

* **Mental Model:** **A high-speed optical conveyor belt carrying packetized image blocks between an imaging sensor and FPGA.**
* **Core Characteristic:** A lightweight point-to-point serial link implemented with FPGA transceiver/GTH/GTX/GTY IP and optical fiber.
* **Key Concept:** The link encodes data in Aurora 8B/10B or 64B/66B blocks, while the application defines image packet, frame, and CRC boundaries.
* **Typical Use:** Streaming high-resolution flat-panel detector data into FPGA DDR4 or a PCIe/DMA path.

---

## 4. Architectural Selection Guide

```text
                  PROTOCOL SELECTION DECISION TREE
                                 │
           Is the device off-board / distant (> 1 Meter)?
                                 │
                 ┌───────────────┴───────────────┐
                YES                             NO
                 │                               │
    Is it an Automotive / Industrial    Is high throughput (> 10 Mbps)
    Multi-node control network?         required (e.g., Flash / Display)?
                 │                               │
        ┌────────┴────────┐             ┌────────┴────────┐
       YES                NO           YES                NO
        │                  │            │                  │
    [ CAN / CAN FD ]   [ RS-232 /    [ SPI ]       Is low pin count /
                         RS-485 ]                   multi-sensor addressing
                                                    needed (e.g., RTC/PMIC)?
                                                           │
                                                  ┌────────┴────────┐
                                                 YES                NO
                                                  │                  │
                                              [ I2C ]            [ UART ]

```

---

## 5. Interview Questions (Comparison Style)

<details>
<summary><b>Q1. SPI vs. I2C – when to use which?</b></summary>

SPI for speed (flash, displays, fast ADCs) when you can spare pins. I2C for many slow devices (sensors, RTC, PMIC, EEPROM) with only 2 wires.
</details>

<details>
<summary><b>Q2. Why is CAN used in cars instead of UART or RS-485?</b></summary>

Multi-master broadcast, priority-based non-destructive arbitration (deterministic latency for important messages), strong error detection and automatic fault confinement, and differential noise immunity.
</details>

<details>
<summary><b>Q3. Synchronous vs. asynchronous serial?</b></summary>

Synchronous protocols (SPI, I2C) share a clock line. Asynchronous ones (UART, CAN) have no clock wire; both sides use the agreed bitrate and resynchronize on signal edges.
</details>

<details>
<summary><b>Q4. How are all these protocols accessed in QNX?</b></summary>

Through user-space resource managers: the app calls `open("/dev/...")`, then `read()`/`write()`, `devctl()` for configuration (or `termios` for serial). A driver crash does not crash the kernel.
</details>

<details>
<summary><b>Q5. A sensor returns all 0xFF. What do you check?</b></summary>

SPI: mode (CPOL/CPHA), CS, MISO wiring, clock speed. I2C: address (7- vs 8-bit), pull-ups, NACK. Generally: power, ground, and a logic analyzer trace.
</details>

---

## 6. Remember

**Speed: Aurora > SPI > UART/I2C/CAN. Wires: I2C 2, CAN 2, UART 2, SPI 4. Distance: CAN/RS-485 > RS-232 > on-board buses.**