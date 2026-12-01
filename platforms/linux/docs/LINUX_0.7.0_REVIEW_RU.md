# NexusPC Linux 0.7.0 — release review

## Изменения
- Added the non-mutating CLI diagnostic `--doctor`; it does not create config/state folders, alter permissions or create the lock file.
- It reports config ownership/modes, token configured (yes/no only), Telegram owner ID configured (yes/no only), libcurl SSL backend and HTTPS protocol support, and whether an existing agent lock is available/held. The probe does not create the lock file.
- It does not send a Telegram request and does not print the token or Telegram ID.
- Config save now treats a zero-byte `write()` as an I/O failure instead of leaving the write loop spinning.
- GUI footer, About text and diagnostic report use `NEXUS_VERSION` from CMake, preventing stale hardcoded version strings.

## Automated validation
- Release CLI build: **passed**.
- CTest: **2/2 passed**.
- CLI smoke/configuration/permissions/metrics checks: **passed**.
- GUI source-contract audit: **13/13** (not a GUI compile).
- Baseline/systemd audit: **23/23**; dashboard audit: **7/7**.
- Optimization audit: **24/24**; security audit: **18/18**.
- Telegram menu audit: **11/11**; recovery audit: **7/7**.
- Doctor source audit: **12/12**; doctor runtime smoke (missing config, redaction, non-mutating permissions): **passed**.

## Not verified here
- Qt6 Widgets is unavailable in this environment, so the Linux GUI target is skipped. Build on a Qt6-equipped CachyOS/KDE system and verify the UI.
- No live Telegram API E2E is performed by the static/CLI doctor checks.
- systemd autostart, desktop-entry launch and user-session behavior must be checked on the target distribution.
