# Setup & Flashing Guide

## 1. Push This Repository to GitHub

Home Assistant's **ESPHome Device Builder** pulls the custom `w5500_wan_monitor` component directly from your GitHub repository (`TheTechDane/ESPHome-NetworkMonitor`).

From your local repo folder (`C:\data\github\ESPHome-NetworkMonitor`), commit and push:

```powershell
cd C:\data\github\ESPHome-NetworkMonitor
git add .
git commit -m "Initial XIAO ESP32C6 + W5500 WAN Network Monitor"
git push -u origin main
```

> **Note:** If your GitHub repo is **private**, ESPHome Device Builder cannot fetch `github://` without authentication. Either make the repo **public**, or copy the `components/w5500_wan_monitor/` folder into your Home Assistant `/config/esphome/components/` directory and change `external_components:` in `wan-monitor.yaml` to:
> ```yaml
> external_components:
>   - source:
>       type: local
>       path: components
> ```

---

## 2. Add Secrets in Home Assistant ESPHome

1. Open **Home Assistant → ESPHome** (ESPHome Device Builder).
2. Click **Secrets** (top right) and make sure these keys exist (see [`esphome/secrets.yaml.example`](../esphome/secrets.yaml.example)):
   ```yaml
   wifi_ssid: "YOUR_MESH_WIFI_SSID"
   wifi_password: "YOUR_MESH_WIFI_PASSWORD"
   api_encryption_key: "YOUR_32_BYTE_BASE64_KEY"
   ota_password: "YOUR_OTA_PASSWORD"
   ap_password: "YOUR_FALLBACK_AP_PASSWORD"
   ```

---

## 3. Create & Flash the Device in ESPHome

1. In ESPHome Device Builder, click **+ New Device → Continue → Skip this step** (or create a new device named `wan-network-monitor`).
2. Click **Edit** on the new device and replace its contents with [`esphome/wan-monitor.yaml`](../esphome/wan-monitor.yaml).
3. Click **Save**, then **Install**:
   - **First flash:** Connect the XIAO ESP32C6 to your computer via USB-C and choose **Plug into this computer** (Web Serial in Chrome/Edge) or **Manual download** + ESPHome Web Flasher.
   - If the XIAO doesn't enter bootloader mode automatically: hold the tiny **BOOT** (`B`) button, press and release **RESET** (`R`), then release **BOOT**.
   - **Future updates:** Once running on your Mesh Wi-Fi, you can flash wirelessly (**OTA**) directly from Home Assistant!

---

## 4. Verify in ESPHome Logs

Plug the USR-ES1 Ethernet cable into a LAN port on your **Cable Company Router**, open **Logs** in ESPHome, and look for:

```text
[I][w5500_wan_monitor]: W5500 initialized (VERSIONR=0x04)
[I][w5500_wan_monitor]: Ethernet PHY Link UP (100Mbps Full-Duplex)
[I][w5500_wan_monitor]: DHCP ACK! IP=192.168.0.42 GW=192.168.0.1 DNS=192.168.0.1 (renew in 1800s)
[I][w5500_wan_monitor]: Cycle: Online=YES | GW=0.6ms(0.0%) | 1.1.1.1=11.4ms(0.0%) | 8.8.8.8=13.2ms(0.0%) | DNS=14.1ms | HTTP=22.5ms | Uptime=100.00%
```

### Quick Troubleshooting
- **`Expected VERSIONR=0x04, got 0x00` or `0xFF`:** Double-check SPI wiring (`D8=SCLK`, `D9=MISO`, `D10=MOSI`, `D3=SCS`, `D2=RST`) and confirm USR-ES1 is getting **3.3V** and **GND**.
- **`Ethernet PHY Link DOWN`:** Check the Ethernet cable and confirm the Cable Router port is active (link LED on the USR-ES1 RJ-45 jack should light up).
- **`DHCP Offer timeout`:** Make sure the Cable Company Router is not in pure Bridge Mode with all DHCP leases exhausted (if it's in Bridge Mode, check whether a second DHCP lease is allowed or use Static IP).

---

## 5. Add the Home Assistant Dashboard (Built-In Cards Only)

1. In Home Assistant, accept the newly discovered **WAN Network Monitor** ESPHome integration (Settings → Devices & Services).
2. Go to **Settings → Dashboards → + Add Dashboard** (e.g., name it `ISP Quality`).
3. Open the new dashboard → click the **pencil icon (Edit)** → click the **three dots (⋮)** → **Raw configuration editor**.
4. Paste the contents of [`homeassistant/dashboard.yaml`](../homeassistant/dashboard.yaml) and click **Save**.

---

## 6. How to Use This as Proof for Your Cable Company

| Symptom in Dashboard | What It Proves |
| --- | --- |
| **Cable Router Ping OK (< 2 ms, 0% loss)** + **ISP Ping (1.1.1.1 & 8.8.8.8) both DOWN or high loss** | **100% ISP / external line outage** — rules out both your mesh network and the cable router's LAN side. |
| **WAN Ethernet Link drops** or **Cable Router Ping times out** | The **Cable Company Router itself is rebooting or freezing**. |
| **ISP Packet Loss > 1–2%** or **ISP Jitter spiking > 20 ms** during peak evening hours | **DOCSIS / cable node congestion or signal noise** — export the 24h/7d history graph screenshots. |
| **ISP Ping OK** + **WAN DNS OK = Off** (or DNS latency > 200 ms) | **Cable ISP's DNS servers are failing/stalling**. |
| **Outage Logbook card** | Exact date/time timestamps and durations of every dropout for ISP support tickets or SLA credits. |
