#!/usr/bin/env python3
"""Static source-contract checks for the Linux 0.6.6 optimization hotfix."""
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
system = (root / "src/system_info.cpp").read_text(encoding="utf-8")
gui = (root / "src/gui_main.cpp").read_text(encoding="utf-8")
checks = {
    "GUI process refresh runs on a worker thread": "processRefreshThread_ = std::thread([this]" in gui,
    "worker result is returned to Qt via queued invocation": "QMetaObject::invokeMethod(this" in gui and "Qt::QueuedConnection" in gui,
    "window destructor joins process and systemd workers before QObject teardown":
        "~MainWindow() override" in gui and "processRefreshThread_.join()" in gui and
        "systemdRefreshThread_.join()" in gui,
    "duplicate process refresh requests are suppressed": "processRefreshInFlight_" in gui,
    "GUI displays a non-blocking loading state": "Сбор списка процессов в фоновом потоке..." in gui,
    "systemd passive polling uses a validated configurable interval": "now - lastSystemdCheckMs_ < systemdRefreshIntervalMs_" in gui and "performance/systemdRefreshIntervalMs" in gui,
    "network address refresh uses its own configurable interval": "now - lastNetworkRefreshMs_ >= networkRefreshIntervalMs_" in gui and "performance/networkRefreshIntervalMs" in gui,
    "performance settings expose system, network and systemd cadence": all(x in gui for x in ("Системная статистика CPU / RAM / диск", "Обновление локальных сетевых адресов", "Проверка состояния systemd")),
    "process refresh remains user-triggered rather than continuously polled": "Обновить процессы" in gui and "только вручную по кнопке" in gui,
    "GUI displays GUI+agent RSS and rolling measured history": "ReadProcessRssBytes(agentPid)" in gui and "Фактические замеры за последнюю минуту" in gui,
    "process RSS is measured by PID using /proc/PID/statm": "ReadProcessRssBytes(int pid)" in system and "/statm" in system,
    "passive systemd checks run in a background worker": "systemdRefreshThread_ = std::thread([this, generation]" in gui,
    "systemd worker results are queued to the GUI thread": "QMetaObject::invokeMethod(this" in gui and "Qt::QueuedConnection" in gui,
    "systemd MainPID is requested and parsed with an integer-range check": "--property=MainPID" in gui and "MainPID=([0-9]+)" in gui and "std::numeric_limits<int>::max()" in gui,
    "initial systemd state lookup is asynchronous": "void loadStartupPreferences()" in gui and "refreshSystemdStateAsync(true)" in gui,
    "memory-history placeholder describes measured samples rather than a prediction": "История фактических измерений за последнюю минуту собирается" in gui,
    "forced systemd checks invalidate older queued results": "++systemdRefreshGeneration_" in gui and "if (generation != systemdRefreshGeneration_) return;" in gui,
    "user-triggered systemd checks still support forced refresh": "refreshSystemdState(true)" in gui,
    "PID baselines use a hash index": "std::unordered_map<int, RawProcess> previousByPid" in system,
    "PID matching no longer performs a nested find_if": "std::find_if(first.begin()" not in system,
    "process stat parser does not allocate a vector of every field": "std::vector<std::string> fields" not in system,
    "process parser checks the command-name delimiters": "const auto open = line.find('(')" in system and "close <= open" in system,
    "meminfo scan stops after total and available are known": "if (total != 0 && available != 0) break;" in system,
    "900 ms two-snapshot CPU interval remains for CLI and Telegram": "sleep_for(std::chrono::milliseconds(900))" in system and " / 0.9 * 100.0" in system,
}
for name, passed in checks.items():
    print(("PASS" if passed else "FAIL") + ": " + name)
failed = [name for name, passed in checks.items() if not passed]
print(f"{len(checks)-len(failed)}/{len(checks)} optimization source checks passed")
sys.exit(1 if failed else 0)
