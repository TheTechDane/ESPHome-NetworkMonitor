# Version History

> **Versioning Policy:** Only the subversion (`1.01` → `1.02` → `1.03`) is incremented unless explicitly requested, and only after confirmation when a milestone or testable change is ready.

## v1.01 (2026-12-25)
- Initial release of **ESPHome-NetworkMonitor** for **Seeed Studio XIAO ESP32C6** + **USR-ES1 (W5500)**.
- Added custom ESPHome component (`w5500_wan_monitor`) using W5500 hardware TCP/IP over SPI (completely isolated from LAN Wi-Fi):
  - DHCP client (with optional static IP support)
  - Multi-target ICMP ping (Cable Router Gateway, `1.1.1.1`, `8.8.8.8`) with latency, jitter, and rolling packet loss %
  - Lightweight UDP DNS lookup check and HTTP `HEAD /generate_204` reachability check
  - Ethernet PHY link/speed/duplex detection and on-device outage/uptime SLA tracking
- Added XIAO ESP32C6 ESPHome configuration (`esphome/wan-monitor.yaml`) with onboard ceramic antenna setup and onboard yellow status LED (`GPIO15`).
- Added built-in Home Assistant dashboard (`homeassistant/dashboard.yaml`), wiring guide (`docs/WIRING.md`), and setup guide (`docs/SETUP.md`).
