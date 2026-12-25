# ESPHome-NetworkMonitor

A tiny, low-bandwidth device that sits directly on your **Cable Company Router** to prove whether your ISP is delivering the uptime and quality you pay for — while reporting live to **Home Assistant** over your private **Mesh Wi-Fi**.

![Completed WAN Network Monitor in 3D-Printed Enclosure](docs/images/pxl-20261225-172741863.jpg)

| Inside the Enclosure (Top View) | Enclosure & Lid Assembly |
| :---: | :---: |
| ![Inside the Enclosure](docs/images/pxl-20261225-172220684.jpg) | ![Enclosure and Lid](docs/images/pxl-20261225-172222361-mp.jpg) |

---

## What Does It Do?

When your internet slows down or drops, it's hard to tell whether the problem is **your own Wi-Fi/mesh** or **your cable company**.

This monitor solves that by splitting the job across two completely separate connections:
- **Wired Ethernet (USR-ES1 / W5500):** Plugs straight into your **Cable Company Router** (ahead of your mesh network) and runs lightweight connectivity checks every 30 seconds.
- **Wi-Fi (XIAO ESP32C6):** Connects to your **Mesh Wi-Fi** and streams live results into **Home Assistant** via ESPHome — so even if your cable internet goes completely dead, Home Assistant still logs the exact outage in real time.

### What It Tracks (Only ~10–15 MB/month)
- **Outages & Uptime %:** Exact timestamps, outage count, last outage duration, total downtime, and SLA uptime percentage.
- **Cable Router vs. ISP Ping:** Pings your Cable Router, Cloudflare (`1.1.1.1`), and Google (`8.8.8.8`) to prove whether a fault is the router itself or the ISP line.
- **Packet Loss % & Jitter:** Rolling packet loss and latency jitter — strong proof of cable/DOCSIS congestion or line noise.
- **DNS & Web (HTTP) Health:** Detects when your ISP's DNS stalls or web traffic fails even if pings still respond.
- **At-a-Glance Status LED:** Uses the XIAO's built-in yellow LED — **Solid** = Healthy, **Slow blink** = Degraded, **Fast blink** = Outage/Link Down.

---

## Home Assistant Dashboard

Built using **100% standard Home Assistant cards** (no HACS or custom cards needed — just paste [`homeassistant/dashboard.yaml`](homeassistant/dashboard.yaml)):

- **ISP Health & SLA Summary:** Live status, internet & Ethernet link state, uptime percentage, outage count, and total downtime.
- **24h Latency & Packet Loss Graphs:** Side-by-side comparison of your Cable Router vs. Cloudflare (`1.1.1.1`) and Google (`8.8.8.8`), plus jitter, DNS, and HTTP response times.
- **7-Day Outage & Link Event Log:** Timestamped history of every disconnect or degradation to share with your ISP.

![Home Assistant WAN & ISP Evidence Dashboard](docs/images/homeassistant-dashboard.png)

---

## What You Need (No Extra Modules or Add-Ons)

- **Hardware:** Seeed Studio **XIAO ESP32C6**, **USR-ES1 (W5500)** Ethernet module, 7 jumper wires, a USB-C power cable (5V 1A+ adapter), and a short Ethernet patch cable.
- **Home Assistant:** Just standard **ESPHome** (no HACS, no MQTT broker, no extra add-ons, and no custom dashboard cards).

---

## Quick Start

1. **Wire the 7 connections** using the diagram below (full details & 3D-case tips in [`docs/WIRING.md`](docs/WIRING.md)).
2. **Flash in Home Assistant ESPHome** using [`esphome/wan-monitor.yaml`](esphome/wan-monitor.yaml) (step-by-step instructions in [`docs/SETUP.md`](docs/SETUP.md)).
3. **Import the dashboard** by pasting [`homeassistant/dashboard.yaml`](homeassistant/dashboard.yaml) into a new Home Assistant dashboard.

---

## Wiring & Assembly

> **WARNING — 3.3V ONLY:** Connect the USR-ES1 `3.3V` pin strictly to the XIAO **`3V3`** pin — **never `5V`**.

![Wiring Diagram](docs/images/wiring-diagram.png)

| Module Layout on Perfboard | Soldered 7-Wire Socket Board |
| :---: | :---: |
| ![Perfboard Layout](docs/images/bredboard-setup-nowires.jpg) | ![Soldered Perfboard Wiring](docs/images/pxl-20261225-133348596.jpg) |

| XIAO ESP32C6 | GPIO | USR-ES1 (W5500) | Function |
| --- | --- | --- | --- |
| **`3V3`** | Power | **`3.3V`** | 3.3V power (~150 mA) |
| **`GND`** | Ground | **`GND`** | Common ground |
| **`D8`** | `GPIO19` | **`SCLK`** | SPI Clock |
| **`D9`** | `GPIO20` | **`MISO`** | SPI Master In / Slave Out |
| **`D10`** | `GPIO18` | **`MOSI`** | SPI Master Out / Slave In |
| **`D3`** | `GPIO21` | **`SCS`** | SPI Chip Select |
| **`D2`** | `GPIO2` | **`RST`** | Hardware Reset |

---

## Technical Details (For Techies)

### Why Dual-Network Works Safely in ESPHome
Standard ESPHome does not allow enabling both its `wifi:` and `ethernet:` components together. Instead, this project includes a custom, non-blocking ESPHome external component (`components/w5500_wan_monitor`) that talks directly to the **W5500's built-in hardware TCP/IP stack** over SPI (`spi::SPIDevice`):

- **Zero Wi-Fi/lwIP conflict:** ESPHome manages Wi-Fi and the native Home Assistant API normally on the ESP32-C6.
- **Complete hardware isolation:** The W5500's hardware sockets (Socket 0 = DHCP UDP, Socket 1 = ICMP IPRAW, Socket 2 = DNS UDP, Socket 3 = HTTP TCP) are completely isolated from the ESP32's Wi-Fi stack — packet routing or bridging between the Cable Router side and your private Mesh LAN is physically impossible.
- **ESPHome 2026+ / ESP-IDF 6.x ready:** Uses `esp-idf` with `include_builtin_idf_components: [esp_driver_gpio, esp_driver_spi]` and pulls the custom component directly from GitHub via `external_components:`.

### Repository Structure

```text
├── components/w5500_wan_monitor/   # Custom ESPHome external component (Python schema + C++ W5500 driver)
├── esphome/
│   ├── wan-monitor.yaml            # Ready-to-flash XIAO ESP32C6 ESPHome config
│   └── secrets.yaml.example        # Wi-Fi / API / OTA secrets template
├── homeassistant/
│   └── dashboard.yaml              # Built-in Home Assistant Lovelace dashboard (no HACS)
├── enclosure/                      # 3D-printed case subproject (separate AGENTS.md & VERSION.md)
├── docs/
│   ├── WIRING.md                   # Pinout table, topology, power & 3D-printed case notes
│   ├── SETUP.md                    # ESPHome flashing, log verification & ISP proof guide
│   └── images/                     # Optimized repo images (originals/ is gitignored)
├── scripts/
│   └── optimize-images.ps1         # Resizes & strips EXIF/GPS from phone photos in originals/
└── VERSION.md                      # Version history (currently v1.04)
```
