#!/usr/bin/env python3
"""Static performance checks for the Windows monitoring optimization regression checks."""
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[2]
ui = (root / "nexus-pc-control/src/ui/window.cpp").read_text(encoding="utf-8")
monitor = (root / "nexus-pc-control/src/sysmon.cpp").read_text(encoding="utf-8")
checks = {
    "main UI timer is reduced to one-second cadence": "SetTimer(hwnd_, kUiTimerId, 1000, nullptr);" in ui,
    "old 500 ms UI timer is absent": "SetTimer(hwnd_, kUiTimerId, 500, nullptr);" not in ui,
    "hidden/minimized windows skip periodic invalidation": "IsWindowVisible(hwnd_) && !IsIconic(hwnd_)" in ui,
    "tray refresh remains independent of window repaint": "UpdateTrayTip();" in ui and "lastTrayTipTick_" in ui,
    "CPU/RAM monitoring publishes under one snapshot lock": "Publish one coherent sample under a single lock" in monitor,
    "CPU, RAM and uptime fields are committed in the same critical section":
        "if (hasCpuSample) snap_.cpuPercent = cpuPercent;" in monitor and
        "if (hasMemorySample)" in monitor and "snap_.uptimeSec = uptimeSeconds;" in monitor,
    "monitor sample no longer locks separately for each metric":
        monitor.split("void Monitor::SampleCpuRam()", 1)[1]
        .split("void Monitor::CheckInternet()", 1)[0]
        .count("std::lock_guard<std::mutex> lk(snapMutex_);") == 1,
    "CPU/RAM/uptime collection is still performed by monitor worker":
        "SampleCpuRam();" in monitor and "void Monitor::ThreadProc()" in monitor,
    "CPU/RAM monitor interval is configurable and persisted": "monitorIntervalMs" in monitor and "monitorIntervalMs" in (root / "nexus-pc-control/src/config.cpp").read_text(encoding="utf-8"),
    "network probe interval is configurable and persisted": "internetCheckIntervalMs" in monitor and "internetCheckIntervalMs" in (root / "nexus-pc-control/src/config.cpp").read_text(encoding="utf-8"),
    "UI exposes both monitoring interval controls": "Частота CPU / RAM" in ui and "Проверка сети" in ui,
    "memory panel measures process Working Set": "GetProcessMemoryInfo(GetCurrentProcess()" in ui and "Working Set" in ui,
    "memory view uses rolling actual samples": "history.emplace_back(now, currentMiB)" in ui and "60 с min " in ui and "max " in ui,
    "settings page is scrollable and clipped": "struct ScrollViewport final" in ui and "case WM_MOUSEWHEEL" in ui and "PushAxisAlignedClip" in (root / "nexus-pc-control/src/ui/d2d.cpp").read_text(encoding="utf-8"),
    "scroll viewport translates hit-testing after wheel scroll": "const float contentY = y + offset;" in ui and "viewport->ScrollBy(-delta * 56.0f);" in ui,
    "scroll viewport restores renderer transform and clip after drawing": "r.PopTransform();" in ui and "r.PopClip();" in ui,
    "manual internet probe wakes the worker immediately": "waitCv_.notify_all();" in monitor and "internetProbeNow_.load()" in monitor,
    "runtime interval changes wake the monitor worker": "monitorIntervalMs_.load() != intervalAtStart" in monitor and "waitCv_.notify_all();" in monitor,
}
for name, passed in checks.items():
    print(("PASS" if passed else "FAIL") + ": " + name)
failed = [name for name, passed in checks.items() if not passed]
print(f"{len(checks)-len(failed)}/{len(checks)} optimization source checks passed")
sys.exit(1 if failed else 0)
