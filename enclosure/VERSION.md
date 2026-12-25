# Enclosure Version History

> **Versioning Policy:** Separate from the main firmware `VERSION.md`. Only the subversion (`1.01` → `1.02` → `1.03`) is incremented unless explicitly requested, and only after confirmation.

## v1.01 (2026-12-25)
- Initialized `enclosure/` subproject structure (`AGENTS.md`, `VERSION.md`, `README.md`, `cad/`, `stl/`).
- Built caliper-locked parametric SolidCraft enclosure (`55.0 × 37.4 × 31.3 mm`) for Seeed Studio XIAO ESP32C6 + USR-ES1 (W5500 Lite) mounted in female pin headers on a `46.0 × 32.9 mm` perfboard.
- Added flush rounded pill USB-C cutout, flush open-top RJ-45 U-slot, top + side W5500 ventilation slots, `GPIO15` status LED pinhole, perfboard hold-down posts, and 4-nub snap-fit lid.
- Committed deliverables: `cad/network_monitor_enclosure.sc`, `cad/network_monitor_enclosure.step`, and support-free print-ready `stl/network_monitor_enclosure.3mf`.
- Test-print notes for future `v1.02`: snap-fit lid is slightly loose; bottom perfboard bay is very tight.
