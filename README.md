# xtreme-house-core

Shared firmware building blocks for xtreme house modules (ESP8266 / Wemos D1 mini). Used by the relay and input firmware.

- `secure_io.h`: encrypted config export/import (PBKDF2-HMAC-SHA256, AES-256-CTR, HMAC-SHA256)
- `trust_anchors.h`: TLS trust anchors for GitHub
- `github_update.h`: release check against GitHub, requires `#define UPD_REPO "owner/repo"` before the include

Use in PlatformIO:

```ini
lib_deps =
    https://github.com/dr-apple/xtreme-house-core.git#v0.1.0
```

**Deutsch:** Gemeinsame Bausteine der Xtreme-House-Firmware (Export-Verschlüsselung, TLS-Zertifikate für GitHub, Update-Prüfung). Verwendet von den Relais- und Eingangs-Firmwares.
