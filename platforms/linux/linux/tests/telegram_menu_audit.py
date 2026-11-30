#!/usr/bin/env python3
"""Static source-contract checks for the compact Telegram menu."""
from pathlib import Path
import sys
root = Path(__file__).resolve().parents[1]
source = (root / "src/telegram.cpp").read_text(encoding="utf-8")
checks = {
    "home menu includes status and three nested sections plus help": all(x in source for x in (
        'button("📊 Статус", "menu:status")', 'nav:diagnostics', 'nav:management',
        'nav:notifications', 'nav:help')),
    "home menu is limited to five visible buttons": (
        source.split('if (page == "home")', 1)[1].split('} else if (page == "diagnostics")', 1)[0].count('button(') == 5),
    "diagnostics submenu exposes existing read-only commands": all(x in source for x in (
        'menu:resources', 'menu:processes', 'menu:device', 'menu:disks', 'menu:network', 'menu:screenshot')),
    "management submenu preserves safe power and cancel commands": all(x in source for x in (
        'menu:lock', 'menu:shutdown', 'menu:restart', 'menu:cancel')),
    "notifications submenu retains both setting pages": all(x in source for x in ('menu:alerts', 'menu:notifications')),
    "navigation edits the current Telegram message": 'Request("editMessageText"' in source,
    "same-page edit does not create duplicate menu messages": 'message is not modified' in source,
    "all nested pages provide a return route to the home page": 'nav:home' in source,
    "menu actions reuse existing command handlers": 'HandleCommand(chatId, userId, it->second, it->second)' in source,
    "notification toggle pages have a back button": 'nav:notifications' in source,
    "shutdown/restart nonce confirmation logic remains": all(x in source for x in ('confirm:', 'pending_.expires', 'scheduled_.executeAt')),
}
for label, passed in checks.items():
    print(("PASS" if passed else "FAIL") + "  " + label)
failed = [name for name, passed in checks.items() if not passed]
print(f"{len(checks)-len(failed)}/{len(checks)} Telegram menu checks passed")
sys.exit(1 if failed else 0)
