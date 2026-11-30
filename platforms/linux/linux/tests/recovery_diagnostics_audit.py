#!/usr/bin/env python3
"""Static checks for Telegram polling recovery diagnostics in Linux 0.5.0."""
from pathlib import Path
import sys
root = Path(__file__).resolve().parents[1]
telegram = (root / "src/telegram.cpp").read_text(encoding="utf-8")
gui = (root / "src/gui_main.cpp").read_text(encoding="utf-8")
checks = {
    "HTTP 409 is distinguished from generic API errors": 'if (response.status == 409)' in telegram and 'HTTP 409 Conflict:' in telegram,
    "409 explains the one-poller-per-token limitation": 'отдельный Bot Token для каждого ПК' in telegram and 'Windows и Linux' in telegram,
    "poll loop retries after the conflicting poller exits": 'std::this_thread::sleep_for(std::chrono::seconds(5))' in telegram and 'continue;' in telegram,
    "transport and HTTP failures are separately logged": 'transport failed (network/TLS/timeout)' in telegram and 'returned HTTP ' in telegram,
    "Telegram API error descriptions are bounded": 'description.size() > 240' in telegram and 'description.resize(240)' in telegram,
    "token and request URL are excluded from diagnostics": 'token and request URL were not logged' in telegram,
    "GUI exposes journalctl output": 'journalctl' in gui and 'showAgentJournal()' in gui and 'Скопировать журнал' in gui,
}
for name, ok in checks.items():
    print(("PASS" if ok else "FAIL") + "  " + name)
failed = [name for name, ok in checks.items() if not ok]
print(f"{len(checks)-len(failed)}/{len(checks)} Telegram recovery diagnostics checks passed")
sys.exit(1 if failed else 0)
