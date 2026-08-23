# Communication Protocols: SPI (Serial Peripheral Interface)

## 1. What is SPI?

**SPI (Serial Peripheral Interface)** is a high-speed, synchronous, full-duplex, master-slave based serial bus protocol. First developed by Motorola, SPI uses a shared clock line driven by the Master to transmit and receive data simultaneously over separate data lines.

In QNX Neutrino, SPI controllers are managed by user-space Resource Managers (e.g., `devb-spi`, `spi-master`) or architecture-specific drivers (`devc-spi-imx`, `devc-spi-rcar`), exposing slave devices via devctl interfaces or raw device nodes under `/dev/spi*`.

---

## 2. Why Do We Need It?

SPI is the preferred interface for short-distance, high-throughput embedded hardware peripherals:

* **High Data Speeds:** Operates at speeds ranging from **10 MHz to 100+ MHz**—drastically faster than UART or I2C.
* **Low Hardware Complexity:** No complex addressing overhead, arbitration logic, or framing headers. Data bits are shifted directly in and out of hardware shift registers.
* **Direct Memory / Sensor Integration:** Interfaces with external NOR/NAND Flash chips, high-speed ADCs/DACs, display modules, ethernet controllers, and IMU motion sensors.

---

## 3. Key Concepts & Physical Signaling

```text
SPI BUS ARCHITECTURAL TOPOLOGY (4-Wire Standard)
------------------------------------------------

┌──────────────────────┐                       ┌──────────────────────┐
│                      │ ──────── SCLK ──────► │                      │
│     SPI MASTER       │ ──────── MOSI ──────► │      SPI SLAVE       │
│    (SoC / MCU)       │ ◄─────── MISO ─────── │   (Sensor / Flash)   │
│                      │ ──────── CS/SS ─────► │                      │
└──────────────────────┘                       └──────────────────────┘

```

### A. Bus Lines & Signals

SPI uses a 4-wire physical topology:

| Signal Line | Full Name | Signal Direction | Primary Purpose |
| --- | --- | --- | --- |
| **SCLK** | Serial Clock | Master $\rightarrow$ Slave | Pulsed by Master to synchronize bit transfers on MOSI/MISO. |
| **MOSI** | Master Out Slave In | Master $\rightarrow$ Slave | Data transmitted from Master to Slave peripheral. |
| **MISO** | Master In Slave Out | Slave $\rightarrow$ Master | Data transmitted from Slave peripheral back to Master. |
| **CS / SS** | Chip Select / Slave Select | Master $\rightarrow$ Slave (Active Low) | Driven LOW by Master to activate a specific Slave peripheral. |

### B. Transmission Range, Clock Rates & Physical Limits

SPI is designed exclusively for short-distance PCB-level communication.

* **Maximum Data Rate:** Typically **10 Mbps to 50 Mbps** (and up to **100+ Mbps** on specialized Quad/Octal SPI controllers).
* **Maximum Distance:** **< 10 cm to 30 cm (a few inches)** on a single PCB. High clock speeds degrade rapidly over wire harnesses due to trace capacitance and electromagnetic interference (EMI).
* **Multi-Slave Topology:** Supports multiple slaves using individual **Chip Select (CS)** lines per slave or by wiring slaves in a **Daisy-Chain** loop.

### C. Clock Polarity (CPOL) and Clock Phase (CPHA)

SPI defines **4 Clock Modes** using two configuration bits to determine when data is sampled and shifted:

* **CPOL (Clock Polarity):** Defines the idle state of SCLK (`0` = Idle Low, `1` = Idle High).
* **CPHA (Clock Phase):** Defines which clock edge samples the data (`0` = First edge, `1` = Second edge).

| SPI Mode | CPOL (Clock Idle) | CPHA (Clock Phase) | Clock Edge Used for Sampling |
| --- | --- | --- | --- |
| **Mode 0** | `0` (Idle Low) | `0` (Leading Edge) | Rising edge (Sample), Falling edge (Shift) |
| **Mode 1** | `0` (Idle Low) | `1` (Trailing Edge) | Falling edge (Sample), Rising edge (Shift) |
| **Mode 2** | `1` (Idle High) | `0` (Leading Edge) | Falling edge (Sample), Rising edge (Shift) |
| **Mode 3** | `1` (Idle High) | `1` (Trailing Edge) | Rising edge (Sample), Falling edge (Shift) |

---

## 4. QNX Driver & Software Layer

In QNX, SPI communication is handled in user space by custom resource managers or standard SPI driver frameworks:

```text
User Application ──► open("/dev/spi0") ──► devctl() / read() / write()
                                              │
                                              ▼
                                   [ devc-spi-* ] (Resource Manager)
                                              │
                                              ▼
                                 SPI Controller (Master Hardware)
                                              │
                                              ▼
                                 SCLK / MOSI / MISO / CS Lines

```

* **`devctl()` Commands:** Software uses SPI-specific commands (`DCMD_SPI_SET_CONFIG`, `DCMD_SPI_XFER`) to set the SPI mode, word size, and transfer speed.
* **Full-Duplex Transfers:** Simultaneous read and write buffers are passed to the driver in a single atomic transaction.

---

## 5. Linux vs. QNX Comparison

| Feature | Linux | QNX Neutrino |
| --- | --- | --- |
| **Driver Location** | Kernel space (`drivers/spi/spidev.c`). | User space (`devc-spi-*`, `spi-master`). |
| **Device Node** | `/dev/spidev0.0`, `/dev/spidev0.1`. | `/dev/spi0`, `/dev/spi1`. |
| **Transfer API** | `ioctl(fd, SPI_IOC_MESSAGE(1), &xfer)`. | `devctl(fd, DCMD_SPI_XFER, &xfer, ...)` or `read()`/`write()`. |
| **Interrupt Handling** | Hard IRQ handler inside Linux kernel. | Interrupt Service Thread (IST) running in user space. |


## Code References

* [SPI (`spi_demo.cpp`)](../../src/communication_protocols/spi_demo.cpp)