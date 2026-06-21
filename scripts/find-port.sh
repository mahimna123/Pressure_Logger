#!/usr/bin/env bash
# List serial ports — run on Mac/Linux to find ESP32 upload port
set -euo pipefail
echo "PlatformIO devices:"
if command -v pio >/dev/null 2>&1; then
  pio device list
else
  echo "  (install PlatformIO first: pip3 install platformio)"
fi
echo ""
echo "macOS serial devices (common ESP32 names):"
ls /dev/cu.usb* /dev/cu.wchusbserial* /dev/cu.SLAB_USBtoUART* 2>/dev/null || echo "  (none found — plug in ESP32 and retry)"
