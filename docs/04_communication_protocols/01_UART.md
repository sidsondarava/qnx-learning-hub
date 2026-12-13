# Communication Protocols: UART (Universal Asynchronous Receiver-Transmitter)

> **In one line:** UART sends bytes over **TX/RX without a clock**; both sides must agree on **baud rate and frame format** (e.g., 115200 8N1). In QNX it is used via `/dev/serN` and `termios`.

## Quick Revision

| Item | Remember |
| :--- | :--- |
| Wires | TX, RX, GND (+ optional RTS/CTS) |
| Clock | None – asynchronous, both sides set same baud |
| Duplex | Full duplex |
| Frame | Start(0) + 5–9 data (LSB first) + optional parity + 1–2 stop(1) |
| 8N1 | 8 data, no parity, 1 stop = 10 bits per byte |
| Throughput | 115200 baud 8N1 ≈ 11.5 KB/s |
| Errors | Framing, parity, overrun, break |
| Flow control | HW: RTS/CTS; SW: XON/XOFF |
| QNX driver | `devc-ser*` (e.g., `devc-ser8250`) → `/dev/ser1` |
| QNX API | `open()` + `tcgetattr()`/`tcsetattr()` + `read()`/`write()` |

---

## 1. What is UART?

**UART (Universal Asynchronous Receiver-Transmitter)** is a hardware-level, asynchronous, full-duplex serial communication protocol. It converts parallel data from a CPU/microcontroller into a sequential bitstream for transmission over physical wires, and vice versa.

In QNX, UART devices (serial ports) are managed by user-space Resource Managers (e.g., `devc-ser8250`, `devc-scl`, `devc-imx`) and exposed as standard character devices under `/dev/ser1`, `/dev/ttyS0`, etc.

---

## 2. Why Do We Need It?

Despite being one of the oldest communication protocols, UART remains critical in embedded systems:

* **System Logging & Debug Console:** Primary interface for early boot output (`startup-*`, `procnto`, and `slogger2`).
* **Inter-Chip Communication:** Low-cost interface for GPS receivers, Bluetooth modules, cellular modems, and microcontroller sub-systems (MCUs).
* **Low Overhead:** Simple 2-wire hardware topology requiring no shared clock line or complex bus protocol stack.

---

## 3. Key Concepts & Framing Mechanism

```text
UART FRAME FORMAT (8N1 Configuration)
--------------------------------------
Idle High (1) ───► [ Start Bit (0) ] ──► [ Data Bits 0-7 (LSB First) ] ──► [ Parity Bit (Opt) ] ──► [ Stop Bit (1) ]

```

### A. Asynchronous Communication & Baud Rate

* **No Shared Clock Line:** Sender and receiver do not share a common clock signal.
* **Baud Rate:** Both endpoints must be manually configured to the exact same transmission speed (e.g., 9600, 115200, 921600 baud) before communication starts.
* **Over-Sampling:** Receivers typically over-sample the line at 16 times (16x) the configured baud rate to locate the center of each incoming bit correctly.

### B. UART Frame Anatomy

A standard UART packet (often configured as **8N1**: 8 Data bits, No parity, 1 Stop bit) consists of:

1. **Start Bit (1 bit):** Driven Low (`0`) to mark the transition from the Idle High state.
2. **Data Payload (5–9 bits):** Transmitted Least Significant Bit (LSB) first (typically 8 bits).
3. **Parity Bit (Optional, 1 bit):** Used for basic error detection (Even, Odd, or None).
4. **Stop Bit (1–2 bits):** Driven High (`1`) to return the line to Idle state and mark frame end.

### C. Hardware Flow Control (RTS / CTS)

To prevent hardware buffer overruns when a receiver's internal FIFO fills up:

* **RTS (Request to Send):** Driven active by the receiver to inform the sender that it is ready to accept data.
* **CTS (Clear to Send):** Checked by the sender before transmitting data bytes.

### D. UART Interrupt Generation: Sender vs. Receiver

Hardware UART controllers (like the 16550/8250 or ARM PL011) utilize hardware FIFO buffers (typically 16 to 64 bytes deep) and generate interrupts to prevent the CPU from constantly polling registers.

```text
               UART HARDWARE FIFO & INTERRUPT TRIGGERS
               ---------------------------------------

[ TRANSMITTER / SENDER ]
CPU / Driver ──► [ TX FIFO Buffer ] ──► Shift Register ──► TX Pin (Wire)
                        │
                        └──► TX INTERRUPT: Generated when TX FIFO is EMPTY or Below Watermark!

[ RECEIVER ]
RX Pin (Wire) ──► Shift Register ──► [ RX FIFO Buffer ] ──► CPU / Driver
                                             │
                                             ├──► RX INTERRUPT: Generated when Watermark Reached!
                                             └──► RX TIMEOUT INTERRUPT: Generated on Idle Line!

```

#### 1. When the Receiver (RX) Generates Interrupts

* **RX FIFO Trigger Level (Watermark Reached):** Triggered when incoming bytes accumulate in the RX FIFO up to a pre-configured threshold (e.g., 1/2 or 3/4 full). Allows the driver to drain multiple bytes in a single burst.
* **Receiver Character Timeout / Idle Timeout:** Triggered when bytes sit in the RX FIFO below the watermark threshold and no new start bits arrive for 3 to 4 character frames. Prevents residual data from remaining stuck in the FIFO.
* **Error Conditions (Line Status):** Triggered on **Parity Error**, **Framing Error** (invalid stop bit), **Break Detect** (line held low), or **Overrun Error** (RX FIFO full when new byte arrives).

#### 2. When the Transmitter / Sender (TX) Generates Interrupts

* **TX FIFO Empty / Below Low-Watermark:** Triggered when the TX FIFO drains below a watermark (or empties completely), signaling to the driver's IST that the hardware is ready for the next data batch.
* **Transmitter Shift Register Empty (Transmit Complete):** Triggered when both the TX FIFO and the internal output shift register are empty (last stop bit has left the wire). Essential for half-duplex (RS-485) direction switching.


---

## 4. QNX Architecture: Serial Drivers (`devc-*`)

In QNX, UART controllers operate via user-space **Resource Managers**:

```text
Client Application ──► open("/dev/ser1") / read() / write()
                           │
                           ▼
                 POSIX termios / ioctl
                           │
                           ▼
          [ devc-ser8250 ] (User-Space Driver)
                           │
             Interrupts / MMU Registers
                           │
                           ▼
            Physical UART Controller Hardware

```

* **`/dev/ser1` Namespace:** The driver mounts character device nodes in `/dev/`.
* **POSIX `termios` Interface:** Standard POSIX functions (`tcgetattr`, `tcsetattr`, `cfsetispeed`, `cfsetospeed`) are used to configure baud rate, parity, stop bits, and flow control.
* **Interrupt Service Threads (IST):** Driver worker threads wait on QNX pulses triggered by UART hardware interrupts to read FIFO buffers into system memory.

---

## 5. Important POSIX & QNX APIs

| API Function | Role |
| --- | --- |
| `tcgetattr(fd, &termios_p)` | Reads current UART configuration (baud rate, control flags, modes). |
| `tcsetattr(fd, optional_actions, &termios_p)` | Applies modified UART configuration settings to the device driver. |
| `cfsetispeed(&termios_p, speed)` | Sets the input baud rate parameter inside a `termios` structure. |
| `cfsetospeed(&termios_p, speed)` | Sets the output baud rate parameter inside a `termios` structure. |
| `tcflush(fd, queue_selector)` | Flushes unread incoming data or unsent outgoing data in the UART buffer. |

---

## 6. Linux vs. QNX Comparison

| Feature | Linux | QNX Neutrino |
| --- | --- | --- |
| **Driver Location** | Kernel space (`drivers/tty/serial/`). | User space (`devc-ser8250`, `devc-imx`, etc.). |
| **Device Nodes** | `/dev/ttyS0`, `/dev/ttyUSB0`, `/dev/ttyAMA0`. | `/dev/ser1`, `/dev/ser2`, `/dev/serusb1`. |
| **Crash Recovery** | UART driver bug causes Kernel Panic. | Driver process crashes, can be restarted without OS reboot. |
| **Configuration API** | Standard POSIX `termios` + `ioctl()`. | Standard POSIX `termios` + `devctl()`. |

---

## 7. Common Mistakes / Gotchas

* **Garbage characters** → baud rate or frame format mismatch.
* **TX/RX not crossed** – TX of one side must go to RX of the other.
* **Missing common GND** – random errors or no data.
* **TTL vs RS-232 levels** – connecting 3.3 V UART directly to RS-232 (±12 V) can damage the board. Use a transceiver.
* **Canonical mode left on** – `read()` waits for newline. Use raw mode (`cfmakeraw()`) for binary protocols.
* **Overrun errors** at high baud – enable flow control or increase driver buffer sizes / priority.

---

## 8. Interview Questions

<details>
<summary><b>Q1. How does UART work without a clock?</b></summary>

Both sides use the same pre-agreed baud rate. The receiver detects the falling edge of the start bit, then samples each bit in its middle (usually with 16× oversampling).
</details>

<details>
<summary><b>Q2. What does 115200 8N1 mean and what is the real data rate?</b></summary>

115200 bits/s, 8 data bits, no parity, 1 stop bit. Each byte uses 10 bits on the wire → about 11,520 bytes/s.
</details>

<details>
<summary><b>Q3. What is a framing error vs. an overrun error?</b></summary>

Framing error: stop bit not high (usually baud mismatch or noise). Overrun: a new byte arrived while the RX FIFO was full, so data was lost.
</details>

<details>
<summary><b>Q4. What is RTS/CTS flow control?</b></summary>

Hardware handshaking: a receiver signals it can accept data via RTS; the sender checks CTS before transmitting. Prevents buffer overflow.
</details>

<details>
<summary><b>Q5. UART vs. RS-232?</b></summary>

UART is the digital logic/protocol (frame format) at TTL levels. RS-232 is an electrical standard (±3…±15 V, inverted, connectors). Same software, different voltages.
</details>

<details>
<summary><b>Q6. How do you configure a serial port in QNX?</b></summary>

`open("/dev/ser1", O_RDWR)`, `tcgetattr()`, set baud with `cfsetispeed()`/`cfsetospeed()`, set data bits/parity/stop bits in `c_cflag`, choose raw mode, apply with `tcsetattr()`, then `read()`/`write()`. Line signals like RTS/DTR can be controlled with `devctl()`.
</details>

<details>
<summary><b>Q7. Why does the RX timeout interrupt exist?</b></summary>

If fewer bytes than the FIFO trigger level arrive, no watermark interrupt fires. The timeout interrupt (after ~4 idle character times) ensures leftover bytes are still delivered.
</details>

---

## 9. Remember

**No clock, same baud. Start-Data-Parity-Stop. 8N1 = 10 bits/byte. QNX: `/dev/serN` + `termios`.**

---

## Code References

* [UART (`uart_demo.cpp`)](../../src/communication_protocols/uart_demo.cpp)
