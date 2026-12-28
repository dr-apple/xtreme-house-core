# xtreme-house-core

**English** · [Deutsch](README.de.md)

Shared firmware building blocks for xtreme house modules (ESP8266 and ESP32). Used by all xtreme house firmware. On the ESP32, web server, update and encryption come from `src/esp32/`, the header names to include are the same. The web server there is `esp_http_server` by Espressif instead of ESPAsyncWebServer.

- `secure_io.h`: encrypted config export/import (PBKDF2-HMAC-SHA256, AES-256-CTR, HMAC-SHA256)
- `trust_anchors.h`: TLS trust anchors for GitHub
- `github_update.h`: release check against GitHub, requires `#define UPD_REPO "owner/repo"` before the include. `updAbort()` cancels a running check, the next `updateTick()` repeats it. On the ESP8266 a check only starts once no web connection is open and enough memory is free, and the web server accepts only a few connections meanwhile (from 0.3.3). `#define UPD_TLS_STACK 7200` before the include provides a larger stack for the encryption, needed with a hardware timer
- `clock_keep.h`: keeps the time across restart, update and crash (ESP8266, from 0.3.5). The schedule keeps running without Wi-Fi, only a power failure clears the time
- `wifi_rescue.h`: `xhWifiRescue(known, idle)` reports when the device has not found its way back to the Wi-Fi for 10 minutes and needs a restart (ESP8266, from 0.3.4). It waits while someone is connected to the setup network
- `host_name.h`: network name from the device name (from 0.3.7), "Küche Licht" becomes `kueche-licht.local`. Without a device name the module ID is used. If the name is already taken, the end of the ID is appended (ESP32: `-2`). A new device name applies without a restart. Test: `test/test_host_name.cpp`
- `wifi_scan.h`: Wi-Fi search for the network settings, `wlanSuche()` from `web_ui.h` shows the list
- `power_reset.h`: switching the power off and on five times deletes the Wi-Fi credentials (ESP8266 only, needs a free flash sector). Test: `test/test_power_reset.cpp`
- `web_update.h`: route `POST /api/update` for firmware uploads, include after `github_update.h`. Aborted uploads are discarded, only one runs at a time, `?md5=` optionally verifies the file. Test: `test/upload.sh <firmware.bin>`
- `web_ui.h`: shared web interface (design, header, tabs, language, backup, firmware, restart); each device supplies only its own views. The header shows the product name with the device name below, the browser tab shows the device name first (from 0.3.7)
- `device_button.h`: reboot button for Home Assistant (MQTT discovery), optionally reports the firmware version
- `multipart.h`: extracts the file from an upload (ESP32 only). Test: `test/test_multipart.cpp`
- `week_plan.h`: weekly timer with 16 switching times, checks and stores the plan as JSON, handles daylight saving time. `web_ui.h` provides the tab for it (view `plan`, needs `/api/plan`). Test: `test/test_week_plan.cpp`
- `web_auth.h`: optional password protection for the web interface (HTTP Basic, hash only)

Use in PlatformIO:

```ini
lib_deps =
    https://github.com/dr-apple/xtreme-house-core.git#v0.3.0
```
