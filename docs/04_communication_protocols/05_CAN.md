# Communication Protocols: CAN (Controller Area Network)

## 1. What is CAN?

**CAN (Controller Area Network)** is a robust, message-based, multi-master broadcast serial bus standard developed by Robert Bosch GmbH. Unlike address-based protocols (like I2C or IP networking), CAN nodes broadcast data frames across the entire physical bus. Every packet contains a prioritized **Message Identifier** rather than destination node addresses.

In QNX Neutrino, CAN hardware controllers are managed by user-space drivers (such as `devct-can-*` or `devc-can-*`) and exposed as device nodes under `/dev/can1`, `/dev/can2`, etc.

---

## 2. Why Do We Need It?

CAN is the dominant networking standard for automotive ECUs, industrial automation, and robotics:

* **High Noise Immunity:** Uses differential voltage signaling to reject common-mode electromagnetic noise in harsh automotive and factory environments.
* **Hardware-Enforced Priority & Arbitration:** Guarantees zero-collision message transmission for critical real-time control loops (e.g., ABS braking, steering control).
* **Fault Confinement & Self-Healing:** Nodes monitor their own error rates and automatically isolate themselves if hardware failures occur, keeping the rest of the bus operational.

---

## 3. Key Concepts & Physical Signaling

```text
CAN DIFFERENTIAL SIGNALING & BUS STATES
---------------------------------------

  Recessive State (Logic 1):    CAN_H = 2.5V, CAN_L = 2.5V  (Diff Voltage = 0V)
  Dominant State  (Logic 0):    CAN_H = 3.5V, CAN_L = 1.5V  (Diff Voltage = 2V)

          +5V ─── [ 120Ω Terminator ] ─── CAN_H Line ─── [ 120Ω Terminator ]
                                           CAN_L Line ───

```

### A. Physical Lines & Differential Voltage

* **CAN_H (CAN High) & CAN_L (CAN Low):** Two twisted-pair wires terminated at both ends with **$120\,\Omega$ termination resistors** to match line impedance ($60\,\Omega$ total bus load).
* **Dominant Bit (`Logic 0`):** Driven actively by transceivers ($\text{CAN\_H} \approx 3.5\text{V}$, $\text{CAN\_L} \approx 1.5\text{V}$; Differential $\Delta V \approx 2.0\text{V}$). Overrides recessive bits.
* **Recessive Bit (`Logic 1`):** Passive bus state held by termination resistors ($\text{CAN\_H} = \text{CAN\_L} \approx 2.5\text{V}$; Differential $\Delta V \approx 0\text{V}$).

### B. Bitwise Non-Destructive Arbitration

When two nodes transmit simultaneously, they compare their transmitted bits against the monitored bus state bit-by-bit:

* If Node A transmits a Recessive bit (`1`) and Node B transmits a Dominant bit (`0`), the bus resolves to **Dominant (`0`)**.
* Node A detects the mismatch, immediately backs off to receive mode, and lets Node B complete transmission without losing a single bit or corrupting the frame.
* **Rule:** **Lower Message Identifier value = Higher Priority on the bus** (ID `0x001` beats ID `0x7FF`).

### C. Standard CAN vs. CAN FD (Flexible Data-Rate)

| Parameter | Standard CAN (CAN 2.0B) | CAN FD (Flexible Data-Rate) |
| --- | --- | --- |
| **Max Payload Size** | Up to **8 Bytes** per frame | Up to **64 Bytes** per frame |
| **Data Phase Speed** | Up to **1 Mbps** (fixed) | Up to **5–8 Mbps** (switches to faster clock during data payload) |
| **Arbitration Speed** | Up to 1 Mbps | Up to 1 Mbps |
| **Identifier Length** | 11-bit (Standard) / 29-bit (Extended) | 11-bit (Standard) / 29-bit (Extended) |

### D. CAN Frame Format (Standard 11-bit CAN 2.0)

```text
CAN 2.0 FRAME LAYOUT
--------------------
[SOF] ──► [11-bit ID] ──► [RTR] ──► [IDE/r0] ──► [DLC (4b)] ──► [0-8 Bytes Data] ──► [CRC (15b)] ──► [ACK] ──► [EOF]

```

1. **SOF (Start of Frame):** Single dominant bit (`0`) synchronizing nodes.
2. **Arbitration Field:** 11-bit (or 29-bit) Message ID + RTR (Remote Transmission Request) bit.
3. **Control Field:** Data Length Code (DLC) specifying payload size ($0$ to $8$ bytes).
4. **Data Field:** $0$ to $8$ bytes of payload.
5. **CRC Field:** 15-bit Cyclic Redundancy Check for bitwise error detection.
6. **ACK Slot:** Transmitting node sends recessive bit; any receiving node that verifies CRC drives this slot dominant (`0`) to acknowledge receipt.

---

## 4. QNX Driver & Software Layer

In QNX Neutrino, CAN controllers are managed via character driver interface nodes:

```text
User Application ──► open("/dev/can1") ──► devctl() / read() / write()
                                              │
                                              ▼
                                   [ devct-can-* ] (Resource Manager)
                                              │
                                              ▼
                                  CAN Controller Hardware (e.g., FlexCAN)
                                              │
                                              ▼
                                   CAN Transceiver (TJA1050)
                                              │
                                              ▼
                                  CAN_H / CAN_L Differential Pair

```

* **Header File:** Uses `<sys/can_dcmd.h>` structures.
* **`devctl()` Commands:**
* `DCMD_CAN_SET_BITRATE`: Sets baud rate ($250\text{ kbps}$, $500\text{ kbps}$, $1\text{ Mbps}$).
* `DCMD_CAN_SET_FILTER`: Configures hardware acceptance masks so the controller only interrupts the CPU for relevant message IDs.
* `DCMD_CAN_READ` / `DCMD_CAN_WRITE`: Transmits or polls incoming CAN messages.



---

## 5. Linux vs. QNX Comparison

| Feature | Linux | QNX Neutrino |
| --- | --- | --- |
| **Networking Architecture** | **SocketCAN** (`socket(PF_CAN, SOCK_RAW, CAN_RAW)`). Uses network stack interfaces (`can0`). | Character device resource managers (`/dev/can1`). Interactions via `devctl()`, `read()`, `write()`. |
| **Driver Location** | Kernel modules (`drivers/net/can/`). | User-space drivers (`devct-can-*`). |
| **Filter Configuration** | Configured via `setsockopt()` on CAN socket handles. | Configured via `DCMD_CAN_SET_FILTER` devctl calls. |


## Code References

* [CAN (`CAN_demo.cpp`)](../../src/communication_protocols/CAN_demo.cpp)