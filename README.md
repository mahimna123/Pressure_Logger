# Pressure Test Logger (ESP32-S3)

Industrial pressure burst-test logger with live WebSocket dashboard, SD card logging, and experiment reports.

Works on **Windows** and **macOS** from the same Git repo. Each machine keeps its own serial port and WiFi settings locally (not committed).

## Hardware

- ESP32-S3 N16R8 dev board
- ADS1115 ADC (I2C: SDA GPIO8, SCL GPIO9)
- WIKA O-10 4–20 mA transmitter + 100 Ω shunt on ADS1115 A0
- MicroSD module (SPI: CS10, MOSI11, SCK12, MISO13)

## Sync between Windows and Mac (same account)

1. Push this repo to GitHub once (steps below).
2. On the other machine: `git clone <repo-url>`
3. On **each** machine, run first-time setup below (secrets + serial port).

Shared in Git: firmware, web UI, `platformio.ini`  
Local per machine: `include/secrets.h`, `platformio.local.ini`

### Push to GitHub (from Windows — one time)

1. Sign in at [github.com](https://github.com) with your account.
2. Click **New repository** → name it `pressure-test-logger` → **Create repository** (no README).
3. In PowerShell:

```powershell
cd C:\Users\Admin\pressure-test-logger
git remote add origin https://github.com/YOUR_USERNAME/pressure-test-logger.git
git push -u origin main
```

Sign in when prompted (browser or personal access token).

### Clone on Mac (same GitHub login)

```bash
cd ~/Projects   # or wherever you keep code
git clone https://github.com/YOUR_USERNAME/pressure-test-logger.git
cd pressure-test-logger

cp include/secrets.h.example include/secrets.h
cp platformio.local.ini.example platformio.local.ini
# Edit secrets.h (WiFi) and platformio.local.ini (Mac serial port)
pio run
```

Open the folder in **Cursor** on Mac: File → Open Folder.

### Keep both machines in sync

```bash
git pull    # before working
git add -A && git commit -m "your message" && git push   # after changes
```

Never commit `include/secrets.h` or `platformio.local.ini` — they stay local on each PC.

---

## First-time setup (both platforms)

### 1. Install PlatformIO

**Mac (recommended):**
```bash
brew install platformio
# or: pip3 install platformio
```

**Windows:**
```powershell
py -m pip install platformio
```

Or install the **PlatformIO IDE** extension in Cursor/VS Code on either OS.

### 2. WiFi credentials (same on both PCs if you want)

```bash
cp include/secrets.h.example include/secrets.h
```

Edit `include/secrets.h` — set `WIFI_SSID`, `WIFI_PASSWORD`, and `TIMEZONE`.

### 3. Serial port (different on each machine)

```bash
cp platformio.local.ini.example platformio.local.ini
pio device list
```

Edit `platformio.local.ini`:

| OS | Example |
|----|---------|
| Windows | `upload_port = COM7` |
| Mac | `upload_port = /dev/cu.usbserial-0001` |

Helper scripts:
- Mac: `./scripts/find-port.sh`
- Windows: `.\scripts\find-port.ps1`

### 4. USB drivers

**Mac:** Usually works out of the box. If needed:
- [CP210x (Silicon Labs)](https://www.silabs.com/developer-tools/usb-to-uart-bridge-vcp-drivers)
- [CH340/CH343 (WCH)](https://www.wch-ic.com/downloads/index.asp?html=CH343SER_EXE)

**Windows:** Install CP210x or CH343 if Device Manager shows Unknown device.

Use the **UART** USB port on the board (not always the native USB port).

---

## Build and upload

```bash
pio run                  # build
pio run -t upload        # flash firmware
pio run -t uploadfs      # flash web dashboard (LittleFS)
pio device monitor       # serial log
```

Dashboard: `http://<esp32-ip>/` or `http://pressurelogger.local/`

---

## Project layout

```
include/secrets.h.example   # WiFi template (copy → secrets.h)
platformio.local.ini.example # Serial port template (copy → platformio.local.ini)
platformio.ini              # Shared build config
src/                        # Firmware
data/                       # Web dashboard (uploaded to LittleFS)
scripts/                    # find-port helpers
```

## ESP32-S3 upload tip

If upload fails, hold **BOOT**, tap **RESET**, release **BOOT**, then upload again.
