#!/usr/bin/env python3
"""Lightweight source-contract checks for the Linux GUI patch.
This does not replace a Qt6 compilation or GUI runtime test.
"""
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
source = (root / "src/gui_main.cpp").read_text(encoding="utf-8")
checks = {
    "dedicated settings page exists": 'makeSettings()' in source and '"Настройки"' in source,
    "dark and light themes are available": '"Тёмная"' in source and '"Светлая"' in source and 'styleSheetForTheme' in source,
    "refresh interval choices are bounded": all(x in source for x in ('1200','2000','5000')),
    "UI preferences use QSettings": 'QSettings::IniFormat' in source and 'QSettings::UserScope' in source,
    "UI preference keys are namespaced": all(x in source for x in ('ui/theme','ui/refreshIntervalMs','ui/animations')),
    "GUI token is not written to QSettings": 'prefs.setValue("token"' not in source and 'prefs.setValue("authorizedUserId"' not in source,
    "page animation can be disabled": '!animationsEnabled_' in source,
    "metric animation can be disabled": 'barAnimation && animationsEnabled' in source,
    "agent stop uses graceful terminate": 'agent_.terminate()' in source,
    "force kill requires an explicit Yes response": 'answer == QMessageBox::Yes' in source and 'agent_.kill()' in source,
    "stop timeout is longer than the old 2.5 seconds": 'singleShot(15000' in source,
    "closing a running GUI asks before stopping agent": 'Перед закрытием остановить Telegram-агент?' in source,
    "old automatic 2.5s kill path is absent": 'waitForFinished(2500)' not in source,
}
for label, passed in checks.items():
    print(("PASS" if passed else "FAIL") + "  " + label)
if not all(checks.values()):
    sys.exit(1)
print(f"All {len(checks)} GUI source-contract checks passed. Qt compilation/runtime is not covered.")

# 0.4.2 regression checks: GUI must control the installed user service, not launch a duplicate.
gui_text = source
extra_checks = [
    ("systemd unit load state is detected", "LoadState" in gui_text and "systemdLoaded_ = ok" in gui_text),
    ("systemd unit active state is detected", "ActiveState" in gui_text and "systemdActive_ = systemdLoaded_" in gui_text),
    ("GUI starts/stops the user service", '"--user", action, "nexuspc-control.service"' in gui_text),
    ("GUI avoids launching child agent when systemd unit is loaded", "if (systemdLoaded_)" in gui_text),
    ("diagnostic clipboard report excludes secrets", "Telegram Bot Token: excluded" in gui_text and "Telegram ID: excluded" in gui_text),
    ("diagnostic disk summary guards unsigned subtraction", "Root disk free:" in gui_text and "snapshot.diskTotalBytes >= snapshot.diskFreeBytes ? snapshot.diskTotalBytes - snapshot.diskFreeBytes : 0" in gui_text),
    ("closing systemd-managed GUI explains background behavior", "оставить Telegram-агент работать в фоне?" in gui_text),
    ("closing systemd-managed GUI can stop the service", '"--user", "stop", "nexuspc-control.service"' in gui_text),
    ("installer requires Qt6 GUI before installing", "nexus-pc-control-gui" in (root / "scripts/install-from-source.sh").read_text(encoding="utf-8")),
    ("installer asks before installing system packages", "Попробовать установить зависимости" in (root / "scripts/install-from-source.sh").read_text(encoding="utf-8") and 'y|yes|д|да)' in (root / "scripts/install-from-source.sh").read_text(encoding="utf-8")),
    ("installer does not enable or start systemd automatically", 'systemctl --user enable' not in (root / "scripts/install-from-source.sh").read_text(encoding="utf-8") and 'systemctl --user start' not in (root / "scripts/install-from-source.sh").read_text(encoding="utf-8")),
    ("service unit quotes executable path", 'ExecStart="@EXECUTABLE@"' in (root / "systemd/nexuspc-control.service.in").read_text(encoding="utf-8")),
    ("installer escapes systemd executable path", 'systemd_double_quote' in (root / "scripts/install-from-source.sh").read_text(encoding="utf-8")),
    ("installer fixes desktop launcher to exact GUI path", 'desktop_exec_quote' in (root / "scripts/install-from-source.sh").read_text(encoding="utf-8")),
    ("uninstaller removes GUI binary and launcher", 'nexus-pc-control-gui' in (root / "scripts/uninstall-user-service.sh").read_text(encoding="utf-8") and 'share/applications/nexus-pc-control.desktop' in (root / "scripts/uninstall-user-service.sh").read_text(encoding="utf-8")),
    ("config save warns about active systemd agent restart", 'agentRunning = agent_.state()!=QProcess::NotRunning || systemdActive_' in gui_text),
    ("agent autostart has a separate systemd toggle", 'agentAutostartCheck_' in gui_text and 'enable", "--now", "nexuspc-control.service' in gui_text),
    ("agent autostart can be disabled without killing the current service", 'disable", "nexuspc-control.service' in gui_text and 'не останавливает уже работающую службу' in gui_text),
    ("GUI autostart respects XDG config path", 'QStandardPaths::ConfigLocation' in gui_text and '/autostart/nexus-pc-control.desktop' in gui_text),
    ("GUI autostart file is written atomically", 'QSaveFile file(guiAutostartFilePath())' in gui_text and 'file.commit()' in gui_text),
    ("GUI and agent autostart are independent settings", 'guiAutostartCheck_' in gui_text and 'agentAutostartCheck_' in gui_text),
    ("dashboard can inspect systemd service logs", 'journalctl' in gui_text and 'showAgentJournal()' in gui_text),
    ("systemd enabled but inactive state is visible", 'systemdEnabled_' in gui_text and 'служба сейчас не активна' in gui_text),
]
for name, ok in extra_checks:
    print(("PASS" if ok else "FAIL") + ": " + name)
failed_extra = [name for name, ok in extra_checks if not ok]
print(f"{len(extra_checks)-len(failed_extra)}/{len(extra_checks)} baseline GUI/systemd checks passed")
if failed_extra:
    raise SystemExit(1)


# 0.6.0 dashboard information and startup responsiveness checks.
system_info_source = (root / "src/system_info.cpp").read_text(encoding="utf-8")
release_checks = {
    "dashboard has a separate root-disk metric card": "MetricCard *cpu_{}, *ram_{}, *disk_{};" in source and "disk_->setMetric" in source,
    "dashboard shows the three load-average intervals": "Средняя нагрузка (1 / 5 / 15 мин)" in source and "s.load15" in source,
    "dashboard shows local IPv4 addresses": "ReadNetworkSummary()" in source and "Локальная сеть:" in source,
    "dashboard shows last refresh time": "lastUpdatedLabel_" in source and "Обновлено:" in source,
    "network refresh is cached instead of running every UI tick": "now - lastNetworkRefreshMs_ >= networkRefreshIntervalMs_" in source,
    "diagnostic report includes new disk and load metrics": "Root disk free:" in source and "Load average (1/5/15m):" in source,
    "first CPU sample no longer blocks for 250 ms": "sleep_for(std::chrono::milliseconds(250))" not in system_info_source,
}
for name, passed in release_checks.items():
    print(("PASS" if passed else "FAIL") + ": " + name)
failed_release = [name for name, passed in release_checks.items() if not passed]
print(f"{len(release_checks)-len(failed_release)}/{len(release_checks)} 0.6.0 dashboard checks passed")
if failed_release:
    raise SystemExit(1)
