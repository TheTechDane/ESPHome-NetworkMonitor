# Wiring & Hardware Guide

## Bill of Materials (No Extra Modules Required)

| Part | Notes |
| --- | --- |
| **Seeed Studio XIAO ESP32C6** | Uses built-in ceramic Wi-Fi antenna & built-in yellow status LED (`GPIO15`) |
| **USR-ES1 (W5500 Ethernet Module)** | Compact 3.3V SPI Ethernet module with RJ-45 jack |
| **7× Jumper Wires** (or soldered wires) | Keep SPI wires short (< 10–15 cm) for clean 8 MHz SPI signaling |
| **USB-C Power Cable + 5V 1A+ Adapter** | Powers both XIAO ESP32C6 and USR-ES1 via the XIAO's 3.3V rail |
| **Short Ethernet Patch Cable** | Connects USR-ES1 RJ-45 to a LAN port on your Cable Company Router |

---

## Network Topology

```text
                        ┌──────────────────────────┐
   Coax / Fiber ───────►│   Cable Company Router   │
      (ISP)             └───┬──────────────────┬───┘
                            │                  │
                      LAN Port 1          LAN Port 2 (RJ-45)
                            │                  │
                            ▼                  ▼
                  ┌──────────────────┐   ┌───────────┐
                  │  Your Mesh Wi-Fi │   │  USR-ES1  │ (W5500 Hardware TCP/IP)
                  │     Network      │   │  (W5500)  │
                  └────────┬─────────┘   └─────┬─────┘
                           │                   │ SPI (Isolated — no routing!)
                    Wi-Fi  │                   │
                 ┌─────────┴─────────┐   ┌─────┴───────────┐
                 │  Home Assistant   │◄─►│  XIAO ESP32C6   │◄── USB-C 5V
                 │    (ESPHome)      │   │ (Wi-Fi -> LAN)  │
                 └───────────────────┘   └─────────────────┘
```

**Why this proves ISP issues:**
- All tests run **directly from the Cable Company Router** over wired Ethernet — bypassing your mesh router and Wi-Fi completely.
- Because the XIAO ESP32C6 reports to Home Assistant over your **Mesh Wi-Fi**, Home Assistant still receives live outage data even when the Cable Router or ISP drops completely.
- Because the W5500 uses its own hardware TCP/IP stack over SPI (not connected to ESP32's Wi-Fi network stack), **no traffic can ever be routed or bridged** between the Cable Router network and your private Mesh LAN.

---

## Pin-to-Pin Wiring Table

![Wiring Diagram](images/wiring-diagram.png)

| Module Layout on Perfboard | Soldered 7-Wire Socket Board |
| :---: | :---: |
| ![Perfboard Layout](images/bredboard-setup-nowires.jpg) | ![Soldered Perfboard Wiring](images/pxl-20261225-133348596.jpg) |

> **WARNING — 3.3V ONLY:** The USR-ES1 **does not have a 5V regulator**. Connect its `3.3V` / `VCC` pin **only** to the XIAO's **`3V3`** pin — **never to `5V`**, or the W5500 chip will be permanently damaged.

| XIAO ESP32C6 Silkscreen | ESP32-C6 GPIO | USR-ES1 (W5500) Pin | Function |
| --- | --- | --- | --- |
| **`3V3`** | Power (3.3V) | **`3.3V`** (or `VCC`) | 3.3V power (~150 mA) |
| **`GND`** | Ground | **`GND`** | Common ground |
| **`D8`** | `GPIO19` | **`SCLK`** (or `SCK`) | SPI Clock |
| **`D9`** | `GPIO20` | **`MISO`** (or `MI`) | SPI Master In / Slave Out |
| **`D10`** | `GPIO18` | **`MOSI`** (or `MO`) | SPI Master Out / Slave In |
| **`D3`** | `GPIO21` | **`SCS`** (or `CS`) | SPI Chip Select |
| **`D2`** | `GPIO2` | **`RST`** | Hardware Reset (recommended) |
| *(not connected)* | — | **`INT`** | Leave unconnected |

### ASCII Wiring Diagram

```text
      XIAO ESP32C6 (USB-C at top)                  USR-ES1 (W5500)
      ┌─────────────────────────┐                 ┌───────────────┐
      │         [USB-C]         │                 │   [ RJ-45 ]   │
      │ D0 (GPIO0)         5V   │                 │               │
      │ D1 (GPIO1)         GND  ├────────────────►│ GND           │
      │ D2 (GPIO2) ────────3V3──┼─────────┐       │               │
      │ D3 (GPIO21)        D10  │         └──────►│ 3.3V          │
      │ D4 (GPIO22)        D9   │                 │               │
      │ D5 (GPIO23)        D8   │                 │               │
      │ D6 (GPIO16)        D7   │                 │               │
      └─────────────────────────┘                 └───────────────┘

  Signal connections:
    XIAO D8  (GPIO19) ────► USR-ES1 SCLK
    XIAO D9  (GPIO20) ────► USR-ES1 MISO
    XIAO D10 (GPIO18) ────► USR-ES1 MOSI
    XIAO D3  (GPIO21) ────► USR-ES1 SCS
    XIAO D2  (GPIO2)  ────► USR-ES1 RST
    XIAO 3V3          ────► USR-ES1 3.3V
    XIAO GND          ────► USR-ES1 GND
```

---

## Onboard Status LED (XIAO ESP32C6 `GPIO15`)

No external LEDs are needed — the XIAO's built-in yellow user LED shows live WAN health:

| LED Pattern | Meaning |
| --- | --- |
| **Solid ON** | WAN Healthy (Ethernet up, internet reachable, low latency & packet loss) |
| **Slow Blink (0.5 Hz)** | Degraded (≥ 2% packet loss, ping > 80 ms, or DNS/HTTP issue) |
| **Fast Blink (2 Hz)** | WAN Outage or Ethernet Link Down |

---

## Notes for Your 3D-Printed Case

1. **Wi-Fi Ceramic Antenna Clearance:** The XIAO ESP32C6's ceramic antenna sits at the bottom edge (opposite the USB-C port). Mount the XIAO so the antenna end faces **away** from the USR-ES1's metal RJ-45 shield and Ethernet cable, with at least ~10–15 mm separation if possible.
2. **Ventilation:** The W5500 chip runs noticeably warm (~40–50 °C) during continuous Ethernet operation. Adding a few small vent slots over the USR-ES1 keeps everything cool.
3. **Cutouts:**
   - **USB-C port** on the XIAO ESP32C6 (for power and initial flashing)
   - **RJ-45 jack** on the USR-ES1 (leave room for the RJ-45 locking tab and link/activity LEDs)
   - **Small pinhole / window** (optional) above the XIAO's yellow LED (`GPIO15`) so you can see status at a glance
4. **Power Stability:** Use a decent **5V / 1A (or higher)** USB power adapter. Avoid unpowered USB hubs or very long thin USB cables that cause voltage sag during Wi-Fi transmit bursts.
