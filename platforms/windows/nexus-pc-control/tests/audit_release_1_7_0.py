#!/usr/bin/env python3
"""Static source-contract checks for NexusPC Windows 1.7.0."""
from pathlib import Path
import sys
root = Path(__file__).resolve().parents[2]
cmake = (root / "nexus-pc-control/CMakeLists.txt").read_text(encoding="utf-8")
rc = (root / "nexus-pc-control/src/res/app.rc").read_text(encoding="utf-8")
rc_template = (root / "nexus-pc-control/src/res/app.rc.in").read_text(encoding="utf-8")
manifest = (root / "nexus-pc-control/src/res/app.manifest").read_text(encoding="utf-8")
ui = (root / "nexus-pc-control/src/ui/window.cpp").read_text(encoding="utf-8")
installer = (root / "installer/NexusPCControl.iss").read_text(encoding="utf-8-sig")
changelog = (root / "CHANGELOG.md").read_text(encoding="utf-8")
checks = {
    "CMake project is version 1.7.0": "VERSION 1.7.0" in cmake,
    "CMake exports NEXUS_VERSION to the application": 'NEXUS_VERSION="${PROJECT_VERSION}"' in cmake,
    "numeric and string resources match 1.7.0": all(
        all(marker in resource for marker in ("1,7,0,0", "1.7.0.0"))
        for resource in (rc, rc_template)
    ),
    "manifest identity matches 1.7.0": 'version="1.7.0.0"' in manifest,
    "About page uses current version": 'Nexus PC Control ZCode 1.7.0' in ui,
    "support report button exists": "Скопировать безопасный отчёт диагностики" in ui and "BuildSupportReport()" in ui,
    "support report is explicitly redacted": all(x in ui for x in ("tokenEnc.empty()", "authorizedUserId > 0", "secrets and personal identifiers are omitted")),
    "support report does not append token or numeric Telegram ID": "out << cfg.tokenEnc" not in ui and "out << cfg.authorizedUserId" not in ui,
    "support report omits device identity, hostname, paths and log contents": all(
        marker not in ui[ui.find("static std::wstring BuildSupportReport()"):ui.find("static const UINT kMsgTray")]
        for marker in ("cfg.deviceId", "GetComputerName", "GetModuleFileName", "app.log", "cfg.configPath")
    ),
    "installer version matches 1.7.0": '#define MyAppVersion "1.7.0"' in installer and "VersionInfoVersion=1.7.0.0" in installer,
    "installer release notes point to 1.7.0": "RELEASE_NOTES_1.7.0_RU.txt" in installer,
    "changelog documents 1.7.0": "## [1.7.0]" in changelog,
}
for name, ok in checks.items(): print(("PASS" if ok else "FAIL") + ": " + name)
failed=[name for name,ok in checks.items() if not ok]
print(f"{len(checks)-len(failed)}/{len(checks)} Windows 1.7.0 release checks passed")
sys.exit(1 if failed else 0)
