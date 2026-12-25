# Version History

> **Versioning Policy:** Only the subversion (`1.01` → `1.02` → `1.03`) is incremented unless explicitly requested, and only after confirmation when a milestone or testable change is ready.

## v1.04 (2026-12-25)
- Added optimized build & finished 3D-printed enclosure photos to `README.md` and `docs/WIRING.md` (closed enclosure hero shot, internal assembly views, and soldered 7-wire perfboard layout).
- Added Home Assistant dashboard screenshot (`docs/images/homeassistant-dashboard.png`) and dashboard overview section to `README.md`.
- Added dedicated `enclosure/` subproject folder with independent `enclosure/AGENTS.md`, `enclosure/VERSION.md`, and `enclosure/README.md`.

## v1.03 (2026-12-25)
- Hardened `esphome/wan-monitor.yaml` by removing the fallback Wi-Fi AP (`ap:`) and `captive_portal:` with an explanatory security comment so the WAN-side monitor never broadcasts an extra hotspot.
- Replaced schematic SVG with a real-photo wiring diagram (`docs/images/wiring-diagram.png`) built from actual XIAO ESP32C6 and USR-ES1 (W5500 Lite) module photos.
- Verified live hardware operation (W5500 SPI + Wi-Fi + onboard status LED + Home Assistant dashboard).

## v1.02 (2026-12-25)
- Fixed ESPHome 2026.12 / ESP-IDF 6.1.1 compilation by explicitly including `esp_driver_gpio` and `esp_driver_spi` in `esphome/wan-monitor.yaml`.
- Fixed `set_update_interval` method signature and switched `uint32_t` log format specifiers to `PRIu32`/`PRIX32` for zero compiler warnings; verified clean build on ESPHome 2026.12.2.
- Simplified secrets (`api_key` and non-secret fallback AP password) and silenced the expected `GPIO15` strapping warning for the XIAO onboard LED.
- Added `scripts/optimize-images.ps1` + gitignored `docs/images/originals/` workflow for optimizing phone photos.
- Added pin-accurate SVG wiring diagram (`docs/images/wiring-diagram.svg`), embedded hardware photo, and reorganized `README.md` from high-level overview down to technical details.

## v1.01 (2026-12-25)
- Initial release of **ESPHome-NetworkMonitor** for **Seeed Studio XIAO ESP32C6** + **USR-ES1 (W5500)**.
- Added custom ESPHome component (`w5500_wan_monitor`) using W5500 hardware TCP/IP over SPI (completely isolated from LAN Wi-Fi):
  - DHCP client (with optional static IP support)
  - Multi-target ICMP ping (Cable Router Gateway, `1.1.1.1`, `8.8.8.8`) with latency, jitter, and rolling packet loss %
  - Lightweight UDP DNS lookup check and HTTP `HEAD /generate_204` reachability check
  - Ethernet PHY link/speed/duplex detection and on-device outage/uptime SLA tracking
- Added XIAO ESP32C6 ESPHome configuration (`esphome/wan-monitor.yaml`) with onboard ceramic antenna setup and onboard yellow status LED (`GPIO15`).
- Added built-in Home Assistant dashboard (`homeassistant/dashboard.yaml`), wiring guide (`docs/WIRING.md`), and setup guide (`docs/SETUP.md`).
