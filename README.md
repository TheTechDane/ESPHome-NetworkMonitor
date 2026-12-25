# ESPHome-NetworkMonitor

A dual-network ISP quality & uptime monitor built with a **Seeed Studio XIAO ESP32C6** and a **USR-ES1 (W5500)** Ethernet module — **no extra hardware modules, no MQTT broker, and no Home Assistant HACS add-ons required**.

- **WAN / Cable Router side (Wired RJ-45 via W5500):** Connects directly to your Cable Company Router (ahead of your mesh network) to measure true ISP quality and uptime without your mesh Wi-Fi in the way.
- **LAN / Mesh side (Built-in Wi-Fi via ESPHome):** Reports all metrics live to **Home Assistant** over ESPHome's native API — so you still see outages in real time even when your Cable Router or ISP drops.
- **Hardware-isolated:** The custom ESPHome component drives the W5500's built-in hardware TCP/IP stack directly over SPI, completely separate from ESP32-C6's Wi-Fi stack (no packet routing or bridging is possible between WAN and LAN).

---

## Features & Low-Bandwidth Proof Metrics

At the default **30-second interval**, total WAN traffic is roughly **10–15 MB/month**:

- **Multi-Target ICMP Ping** (Gateway, `1.1.1.1`, `8.8.8.8`): Latency (ms), **Jitter (ms)**, and **Rolling Packet Loss (%)** — separates Cable Router problems from ISP backbone/line issues.
- **DNS Resolution Check:** Tiny UDP A-record query to your ISP's DHCP-assigned DNS server (latency + pass/fail).
- **HTTP Reachability Check:** Lightweight `HEAD /generate_204` check (~200 bytes) to confirm real web traffic flows.
- **Ethernet PHY & DHCP Health:** Link Up/Down, 10/100 Mbps speed, duplex, and WAN-side IP/Gateway/DNS.
- **On-Device SLA Counters:** Internet Online status, Outage Count, Last Outage Duration, Total Downtime, and Uptime %.
- **Built-In Status LED:** Uses the XIAO ESP32C6's onboard yellow LED (`GPIO15`) — Solid = Healthy, Slow Blink = Degraded, Fast Blink = Outage/Link Down.

---

## Repository Structure

```text
├── components/w5500_wan_monitor/   # Custom ESPHome external component (Python + C++ W5500 driver)
├── esphome/
│   ├── wan-monitor.yaml            # Ready-to-flash XIAO ESP32C6 ESPHome config
│   └── secrets.yaml.example        # Wi-Fi / API / OTA secrets template
├── homeassistant/
│   └── dashboard.yaml              # Built-in Home Assistant Lovelace dashboard (no HACS)
├── docs/
│   ├── WIRING.md                   # Pinout table, ASCII diagram, 3D-case & power notes
│   └── SETUP.md                    # GitHub, ESPHome flashing, troubleshooting & ISP proof guide
└── VERSION.md                      # Version history (starts at v1.01)
```

---

## Quick Start

1. **Wire the hardware:** Follow [`docs/WIRING.md`](docs/WIRING.md) (7 wires, **3.3V only** on USR-ES1).
2. **Flash via Home Assistant ESPHome:** Follow [`docs/SETUP.md`](docs/SETUP.md) using [`esphome/wan-monitor.yaml`](esphome/wan-monitor.yaml).
3. **Import the dashboard:** Paste [`homeassistant/dashboard.yaml`](homeassistant/dashboard.yaml) into a new Home Assistant dashboard.
