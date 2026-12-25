# 3D-Printed Enclosure (`ESPHome-NetworkMonitor`)

Custom 3D-printable enclosure for the **Seeed Studio XIAO ESP32C6** + **USR-ES1 (W5500 Lite)** WAN Network Monitor (mounted in female pin headers on a `46.0 × 32.9 mm` perfboard), designed parametrically in **SolidCraft**.

## Folder Layout

```text
enclosure/
├── AGENTS.md                           # Enclosure-specific design constraints & SolidCraft rules
├── VERSION.md                          # Separate enclosure version history (currently v1.01)
├── README.md                           # This file
├── cad/
│   ├── network_monitor_enclosure.sc    # Parametric SolidCraft source (24 named parameters)
│   └── network_monitor_enclosure.step  # Neutral STEP assembly
└── stl/
    └── network_monitor_enclosure.3mf   # Ready-to-slice print plate (base + flipped lid on Z=0)
```

## v1.01 Specifications (`55.0 × 37.4 × 31.3 mm`)
- **Hardware fit:** `46.0 × 32.9 mm` black perfboard (`1.7 mm` under-board solder pins) with XIAO ESP32C6 + USR-ES1 in female headers (`54.2 mm` overall length, `24.6 mm` RJ-45 height above perfboard bottom).
- **USB-C cutout:** Flush, tight pill-shaped opening (`10.4 × 4.2 mm`, `R = 1.9 mm` ends, `0.4 mm` outer lead-in fillet).
- **RJ-45 cutout:** Flush open-top U-slot (`16.7 mm` wide) for support-free printing and drop-in board assembly.
- **Cooling & status LED:** 5 top exhaust slots + 3 side intake slots per side over the W5500 bay; `2.2 mm` pinhole over the XIAO `GPIO15` yellow LED.
- **Retention & lid:** Side perfboard ledges (`2.3 mm` pin clearance), front/rear end-stops, lid hold-down posts over the empty left perfboard columns, and 4-nub snap-fit lid with `-X` thumbnail pry notch.

## Recommended Print Settings
- **Supports:** None (base and flipped lid are oriented flat in `network_monitor_enclosure.3mf`).
- **Layer height / walls:** `0.2 mm` layer height, 3 perimeters/walls, PLA or PETG.

## Design Checklist
- [x] Confirm soldered perfboard + female-header stack dimensions (`46.0 × 32.9 mm`, `54.2 mm` total length, `24.6 mm` stack height)
- [x] Flush rounded USB-C power cutout (XIAO ESP32C6)
- [x] Flush open-top RJ-45 cutout (USR-ES1)
- [x] Ventilation slots over W5500 chip (top + both sides)
- [x] Pinhole for XIAO yellow status LED (`GPIO15`)
- [x] Snap-fit lid closure + perfboard hold-down posts

## Known v1.01 Fit Notes (for future `v1.02`)
- Snap-fit lid is slightly loose (tighten lid lip clearance / nub engagement slightly).
- Bottom perfboard bay is very tight (add `+0.2–0.3 mm` clearance on perfboard width/length).
