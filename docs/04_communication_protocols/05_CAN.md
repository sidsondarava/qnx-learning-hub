# Communication Protocols: CAN (Controller Area Network)

> **In one line:** CAN is a **differential, multi-master broadcast** bus where frames carry a **message ID (not an address)**; when nodes collide, **lowest ID wins** arbitration without losing data.

## Quick Revision

| Item | Remember |
| :--- | :--- |
| Wires | CAN_H, CAN_L (twisted pair) |
| Termination | 120 Ω at **both** ends (≈ 60 Ω measured across bus) |
| Dominant (0) | CAN_H ≈ 3.5 V, CAN_L ≈ 1.5 V (diff ≈ 2 V) |
| Recessive (1) | Both ≈ 2.5 V (diff ≈ 0 V) |
| Arbitration | Bitwise, non-destructive; **lower ID = higher priority** |
| IDs | 11-bit (standard), 29-bit (extended) |
| Payload | Classic CAN: 0–8 bytes; CAN FD: up to 64 bytes |
| Speed | Classic up to 1 Mbps; CAN FD data phase up to ~5–8 Mbps |
| Error checks | CRC, ACK, bit, stuff, form errors |
| Bit stuffing | After 5 equal bits, insert 1 opposite bit |
| Error states | Error Active → Error Passive (TEC/REC > 127) → Bus Off (TEC > 255) |
| QNX | CAN resource manager → `/dev/canN`, `devctl(DCMD_CAN_*)` |

---

## 1. What is CAN?

**CAN (Controller Area Network)** is a robust, message-based, multi-master broadcast serial bus standard developed by Robert Bosch GmbH. Unlike address-based protocols (like I2C or IP networking), CAN nodes broadcast data frames across the entire physical bus. Every packet contains a prioritized **Message Identifier** rather than destination node addresses.

In QNX Neutrino, CAN hardware controllers are managed by user-space CAN drivers (`dev-can-*`, provided by the BSP) and exposed as device nodes such as `/dev/can1`.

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
                                   [ dev-can-* ] (Resource Manager)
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
| **Driver Location** | Kernel modules (`drivers/net/can/`). | User-space drivers (`dev-can-*`). |
| **Filter Configuration** | Configured via `setsockopt()` on CAN socket handles. | Configured via `DCMD_CAN_SET_FILTER` devctl calls. |

---

## 6. Error Handling & Fault Confinement

```text
          TEC or REC > 127            TEC > 255
 ERROR ACTIVE  ─────────────►  ERROR PASSIVE  ─────────────►  BUS OFF
 (normal, sends active          (sends passive error           (node disconnects;
  error flags)                   flags, waits longer)           needs 128×11 recessive
      ▲                                                          bits to recover)
      └──────────────── counters decrease on success ────────────┘
```

* **TEC / REC:** Transmit / Receive Error Counters inside each controller.
* A faulty node removes **itself** from the bus, so it cannot block the rest of the network.

---

## 7. Common Mistakes / Gotchas

* **Missing termination** (or 3 resistors) → reflections, errors. Measure ≈ 60 Ω between CAN_H and CAN_L with power off.
* **Bitrate mismatch** → constant error frames, node goes Bus Off.
* **Single node on a bus** → no ACK, transmitter keeps retrying (ACK error).
* **Wrong ID priority design** – safety messages must have the **lowest** IDs.
* **Too much bus load** (> ~70%) → low-priority IDs see long latency.

---

## 8. Interview Questions

<details>
<summary><b>Q1. How does CAN arbitration work?</b></summary>

All nodes send their ID bit by bit and read back the bus. Dominant (0) overrides recessive (1). A node that sends 1 but reads 0 stops and becomes a receiver. The lowest ID wins, and its frame is not corrupted (non-destructive).
</details>

<details>
<summary><b>Q2. Why is CAN differential?</b></summary>

Noise affects both wires equally; the receiver only looks at the difference, so common-mode noise cancels out. Ideal for cars and factories.
</details>

<details>
<summary><b>Q3. Why 120 Ω termination at both ends?</b></summary>

Matches the cable's characteristic impedance to prevent signal reflections, and provides the path that pulls the bus back to recessive.
</details>

<details>
<summary><b>Q4. What is bit stuffing?</b></summary>

After 5 consecutive identical bits, the transmitter inserts one opposite bit so receivers can keep their clocks synchronized. Receivers remove it; a 6th identical bit is a stuff error.
</details>

<details>
<summary><b>Q5. Explain error active, error passive and bus off.</b></summary>

Based on TEC/REC counters. Error active: normal. Error passive (> 127): node may still communicate but signals errors passively. Bus off (TEC > 255): node stops transmitting until it recovers.
</details>

<details>
<summary><b>Q6. CAN vs. CAN FD?</b></summary>

CAN FD keeps the same arbitration but allows up to 64 bytes per frame and switches to a faster bitrate during the data phase.
</details>

<details>
<summary><b>Q7. How is CAN accessed on QNX vs. Linux?</b></summary>

Linux: SocketCAN (`socket(PF_CAN, ...)`, network interface `can0`). QNX: a user-space CAN resource manager (`/dev/canN`) used via `devctl()` / `read()` / `write()`.
</details>

---

## 9. Remember

**Differential, 120 Ω × 2, ID not address, lowest ID wins, 8 bytes (FD: 64), Error Active → Passive → Bus Off.**


## Code References

* [CAN (`CAN_demo.cpp`)](../../src/communication_protocols/CAN_demo.cpp)