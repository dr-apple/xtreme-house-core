# xtreme-house-core

**English** · [Deutsch](README.de.md)

Shared firmware building blocks for xtreme house modules (ESP8266 and ESP32). Used by all xtreme house firmware. On the ESP32, web server, update and encryption come from `src/esp32/`, the header names to include are the same. The web server there is `esp_http_server` by Espressif instead of ESPAsyncWebServer.

- `secure_io.h`: encrypted config export/import (PBKDF2-HMAC-SHA256, AES-256-CTR, HMAC-SHA256)
- `trust_anchors.h`: TLS trust anchors for GitHub
- `github_update.h`: release check against GitHub, requires `#define UPD_REPO "owner/repo"` before the include. `updAbort()` cancels a running check, the next `updateTick()` repeats it
- `web_update.h`: route `POST /api/update` for firmware uploads, include after `github_update.h`. Aborted uploads are discarded, only one runs at a time, `?md5=` optionally verifies the file. Test: `test/upload.sh <firmware.bin>`
- `web_ui.h`: shared web interface (design, header, tabs, language, backup, firmware, restart); each device supplies only its own views
- `device_button.h`: reboot button for Home Assistant (MQTT discovery), optionally reports the firmware version
- `multipart.h`: extracts the file from an upload (ESP32 only). Test: `test/test_multipart.cpp`
- `web_auth.h`: optional password protection for the web interface (HTTP Basic, hash only)

Use in PlatformIO:

```ini
lib_deps =
    https://github.com/dr-apple/xtreme-house-core.git#v0.2.0
```
