# Enclosure Subproject Rules (`enclosure/`)

## Scope
This folder contains the 3D-printed enclosure design for **ESPHome-NetworkMonitor** (Seeed Studio **XIAO ESP32C6** + **USR-ES1 W5500 Lite**).
It is versioned and developed independently from the main ESPHome firmware in the repository root.

## Versioning Policy
- Track enclosure versions in `enclosure/VERSION.md` (starts at `v1.01`).
- **Only increment the subversion** (`1.01` → `1.02` → `1.03`) unless the user explicitly instructs a major version change.
- **Never bump automatically** on small edits — always ask the user before incrementing the subversion.

## Mandatory Pre-Commit Privacy & Security Audit
Before preparing any commit/push, verify no personal paths/usernames, sensitive metadata, or unoptimized/EXIF-tagged photos are included in staged/tracked files.

## CAD Tooling
- **Preferred CAD tool:** **SolidCraft** (`solidcraft_execute` via `C:\Program Files\SolidCraft\solidcraft-cli.exe`).
  - Use **live desktop mode** (`127.0.0.1:27878`) when SolidCraft desktop is open, or **headless mode** otherwise.
  - Export neutral `.step` into `enclosure/cad/` and 3D-printable `.stl` / `.3mf` into `enclosure/stl/`.
  - Inspect exports in the interactive CAD Viewport (`gemcad_viewer_open`) before finalizing.

## Hardware & Mechanical Design Constraints
- **Boards inside the case (no extra modules):**
  1. **Seeed Studio XIAO ESP32C6** (~21.0 × 17.8 mm PCB, USB-C port on top edge, ceramic Wi-Fi antenna on bottom edge, yellow user LED on `GPIO15`).
  2. **USR-ES1 (W5500 Lite)** (~23.0 × 25.0 mm PCB with HanRun RJ-45 jack, 2×6 pin headers on left/right edges).
  *(Always confirm exact caliper measurements with the user before locking final tolerances!)*
- **Required cutouts & clearances:**
  - **USB-C cutout** with plug overmold clearance (~12 × 7 mm minimum opening).
  - **RJ-45 cutout** with locking tab clearance and visibility for link/activity LEDs.
  - **Wi-Fi ceramic antenna clearance:** Orient the XIAO antenna end away from the USR-ES1 metal RJ-45 shield (target ≥ 10–15 mm separation, no metal blocking the antenna).
  - **Ventilation slots:** Over the W5500 chip (runs ~40–50 °C during continuous Ethernet operation).
  - **Status LED window/pinhole (optional):** Aligned over XIAO `GPIO15` yellow LED.
  - **Wire routing space:** Room for 7 short soldered wires between the XIAO and USR-ES1.
- **3D Printing (FDM) defaults:**
  - Minimum wall thickness ≥ 1.6–2.0 mm, standard print clearance 0.25–0.30 mm for snap-fits/lids, minimal/no supports where possible.
