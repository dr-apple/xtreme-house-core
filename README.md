# xtreme-house-core

**English** · [Deutsch](README.de.md)

Shared firmware building blocks for xtreme house modules (ESP8266 / Wemos D1 mini). Used by the relay, input and dimmer firmware.

- `secure_io.h`: encrypted config export/import (PBKDF2-HMAC-SHA256, AES-256-CTR, HMAC-SHA256)
- `trust_anchors.h`: TLS trust anchors for GitHub
- `github_update.h`: release check against GitHub, requires `#define UPD_REPO "owner/repo"` before the include. `updAbort()` cancels a running check, the next `updateTick()` repeats it
- `web_update.h`: route `POST /api/update` for firmware uploads, include after `github_update.h`. Aborted uploads are discarded, only one runs at a time, `?md5=` optionally verifies the file. Test: `test/upload.sh <firmware.bin>`
- `web_ui.h`: shared web interface (design, header, tabs, language, backup, firmware, restart); each device supplies only its own views
- `device_button.h`: reboot button for Home Assistant (MQTT discovery), optionally reports the firmware version
- `web_auth.h`: optional password protection for the web interface (HTTP Basic, hash only)

Use in PlatformIO:

```ini
lib_deps =
    https://github.com/dr-apple/xtreme-house-core.git#v0.1.9
```
