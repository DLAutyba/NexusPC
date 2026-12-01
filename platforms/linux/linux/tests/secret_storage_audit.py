#!/usr/bin/env python3
"""Static source-contract checks for Linux 0.7.1 Secret Service storage."""
from pathlib import Path
import sys
root = Path(__file__).resolve().parents[1]
src = root / "src"
config = (src / "config.cpp").read_text(encoding="utf-8")
header = (src / "config.h").read_text(encoding="utf-8")
secret = (src / "secret_store.cpp").read_text(encoding="utf-8")
secret_h = (src / "secret_store.h").read_text(encoding="utf-8")
cmake = (root / "CMakeLists.txt").read_text(encoding="utf-8")
installer = (root / "scripts/install-from-source.sh").read_text(encoding="utf-8")
gui = (src / "gui_main.cpp").read_text(encoding="utf-8")
main = (src / "main.cpp").read_text(encoding="utf-8")

checks = {
    "libsecret backend is compiled when development files exist": "pkg_check_modules(LIBSECRET QUIET IMPORTED_TARGET libsecret-1)" in cmake and "NEXUS_HAVE_LIBSECRET=1" in cmake,
    "Secret Service schema is application- and purpose-scoped": '"com.nexuspc.Control"' in secret and '"telegram-bot-token"' in secret,
    "token writes use the default Secret Service collection": "SECRET_COLLECTION_DEFAULT" in secret and "secret_password_store_sync" in secret,
    "token reads use libsecret and free returned secret memory": "secret_password_lookup_sync" in secret and "secret_password_free(password)" in secret,
    "write is verified by an exact read-back before success": "verified != token" in secret and "LookupTelegramToken(verified, found, error)" in secret,
    "config serialization never writes the token field": 'root.Set("token"' not in config and "Bot Token is deliberately never serialized" in config,
    "config save stores keyring token before writing JSON": "StoreTelegramToken(config_.token, error)" in config and "return WriteConfigFile(path_, config_, error);" in config,
    "legacy migration writes and verifies before atomic JSON rewrite": config.index("StoreTelegramToken(legacyToken, error)") < config.index("WriteConfigFile(path_, config_, error)", config.index("StoreTelegramToken(legacyToken, error)")),
    "legacy plaintext file is preserved when keyring migration fails": "Миграция старого токена остановлена; config.json не изменён" in config,
    "no silent plaintext fallback exists in missing-backend path": "Открытый текстовый fallback отключён" in secret,
    "doctor skips secret resolution and migration": 'store.Load(error, false, false)' in main and "if (!resolveSecrets)" in config,
    "GUI keyring operations are moved to worker threads": "configWorker_ = std::thread" in gui and "loaded.Load(error)" in gui,
    "installer requires libsecret development files": 'pkg-config --exists libsecret-1' in installer,
    "config load supports separate secret-resolution mode": "bool Load(std::string& error, bool repairPermissions = true, bool resolveSecrets = true);" in header,
}
for label, ok in checks.items():
    print(("PASS" if ok else "FAIL") + "  " + label)
if not all(checks.values()):
    sys.exit(1)
print(f"All {len(checks)} Secret Service static checks passed. This is not a D-Bus integration test.")
