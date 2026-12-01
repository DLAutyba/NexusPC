# NexusPC Windows 1.7.0 — release review

## Изменения
- About page now offers a one-click support report. It reports app version, platform, CPU/RAM snapshot, uptime, network state, Telegram polling state, worker health, last successful poll age, and whether a token/account are configured.
- Report is explicitly redacted: no token, Telegram user ID, installation ID, computer name, config path, or log contents.
- Logger checks the 1 MiB size threshold before every append and rotates the previous active log to `app.2.log`. The earlier one-shot rotation latch was removed.
- CMake, executable resources, manifest and Inno Setup metadata are synchronized to 1.7.0.

## Automated source checks
- Release metadata and redacted report audit: **12/12**.
- Extended regression audit (installer metadata, Telegram User-Agent, menu, pairing and existing control flow): **34/34**.
- Log-rotation source audit: **5/5**.
- Monitoring/UI optimization regression audit: **18/18**.
- C++ delimiter/comment/string scan passed for `window.cpp`, `log.cpp` and `tgapi.cpp`; application manifest XML parsed successfully.

These are static/source-contract checks, not compilation or runtime verification.

## Not verified here
- No native Windows MSVC/MinGW compile was run in this environment.
- No Inno Setup 6/7 installer was compiled.
- Clipboard UI, log rotation under sustained writes, DPI/layout and Windows 10/11 tray lifecycle need runtime tests.
- Live Telegram behavior and destructive power actions were not exercised.

## Windows acceptance checklist
1. Build with `build.bat mingw -Clean` or `build.bat msvc -Clean`.
2. If building MinGW from the portable bundle, confirm 7-Zip is installed; Inno Setup 6/7 is needed only for the installer.
3. Run on Windows 10 and Windows 11; inspect About page at 100%, 125% and 150% scaling.
4. Copy the support report and verify it contains no token, Telegram ID, installation ID, hostname, config path or log contents.
5. Generate enough log entries in a test build to cross 1 MiB; verify `app.2.log` is retained and a fresh `app.log` is created.
6. Verify existing pairing, Telegram menu, confirmation flow, tray behavior and startup settings.
