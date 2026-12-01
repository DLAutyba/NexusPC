# NexusPC ZCode

A standalone Windows desktop application with a Direct2D dashboard and system-tray agent. It lets one authorised Telegram account monitor and control its own Windows PC through a Telegram bot created by the PC owner.

> **Status:** NexusPC ZCode 1.7.0 stability source candidate. It adds a redacted one-click support report and fixes ongoing log rotation. The 1.6.6 scrollable settings and measured Working Set history remain included. Static source audits are included; Windows-native compilation, installer packaging and runtime validation have not yet been performed for this candidate. The ZIP contains source, not a signed or prebuilt EXE.

## Telegram menu in 1.6.1

The `/start` home screen is limited to five entries: Status, Diagnostics, Management, Notifications and Help. Details live in nested pages with Back navigation. Navigation edits the existing Telegram message; the existing text commands and guarded shutdown/restart confirmation flow remain available.

Release review: [`docs/WINDOWS_1.7.0_REVIEW_RU.md`](docs/WINDOWS_1.7.0_REVIEW_RU.md).

## Features

- Custom Direct2D/DirectWrite dark dashboard with labelled navigation and Windows controls for text entry.
- Windows 10/11 x64 app with system-tray agent, optional autostart and independent window/tray behaviour settings.
- Telegram Bot API long polling over HTTPS using WinHTTP.
- Token storage with Windows DPAPI (`CurrentUser`) and a restricted app-data DACL.
- Pairing started on the PC, using a short-lived high-entropy code, rate limiting and desktop approval.
- CPU, RAM, uptime, network and process information.
- Stable per-installation device ID (`/device`) and local disk capacity/free-space report (`/disks`).
- Optional `/alerts` for sustained CPU/RAM load (90% for at least 60 seconds, recovery below 85%).
- Optional startup and confirmed Windows shutdown/restart notices (`/notifications`), disabled by default.
- Explicit user-requested screenshot delivery; no webcam or microphone capture.
- Shutdown/restart confirmation with single-use callbacks and a cancellation window.
- Optional Wake-on-LAN support.
- Local Telegram API mock server and E2E driver for development.
- Redacted support report with system/agent health; secrets and identifying values are deliberately omitted.

## Security model and limitations

- Create a **separate Telegram bot per PC installation**. Do not share one token with another polling client or webhook integration.
- NexusPC checks the bot's webhook configuration and does not delete or overwrite an existing webhook.
- Production connections are restricted to `https://api.telegram.org`. HTTP is permitted only for a loopback mock endpoint in test mode.
- Only one paired private Telegram account is authorised. Group chats and unauthorised accounts cannot issue commands.
- There is no arbitrary CMD/PowerShell execution interface.
- Screenshots are user-requested via Telegram; the application does not access a webcam or microphone.
- A powered-off PC cannot receive Telegram commands. Wake-on-LAN depends on firmware, network adapter and local network configuration.
- The installer is not code-signed. Do not bypass SmartScreen warnings unless you built the app yourself or verified the release source and checksum.
- DPAPI protects stored tokens for the current Windows account; it is not protection against malware running as that user.

## Performance settings (1.6.6)

The Settings page lets users choose CPU/RAM sampling (1, 2 or 5 seconds) and Telegram-endpoint reachability checks (15, 30 or 60 seconds). Values are persisted and applied live. The page also shows the process Working Set and measured min/average/max values from the last 60 seconds; sampling cadence primarily changes CPU wakeups rather than RAM allocation. The Settings page supports mouse-wheel scrolling on smaller screens.

## Build on Windows

### Requirements

- Windows 10/11 x64.
- CMake 3.20+ (`winget install --id Kitware.CMake -e` if missing).
- Visual Studio 2022 Build Tools with **Desktop development with C++** and a Windows SDK, or MinGW-w64 x64.
- 7-Zip is needed only to extract the first-run portable MinGW bundle. Install from <https://www.7-zip.org/> or run `winget install --id 7zip.7zip -e`.
- Inno Setup 6.3+ or 7 (optional, installer only).

Run `build.bat`. The script prefers Visual Studio 2022 if present; otherwise it offers to download a pinned WinLibs GCC 16.2 x64 UCRT/SEH archive (about 105 MB compressed), validates its SHA-256 and extracts it to `%LOCALAPPDATA%\NexusPC\toolchains`. It does not modify the system PATH or registry and does not require administrator rights. The same portable compiler cache is reused by the separate Claude project under the same Windows account.

```powershell
.\build.bat
.\build.bat mingw
.\build.bat msvc
.\build.bat mingw -NoInstaller
.\build.bat auto -Clean
```

Add `-NoBootstrap` to forbid downloads and use only already installed compilers. MinGW builds use Ninja when available, otherwise MinGW Makefiles. Separate build directories are used for production and test builds and for each compiler.

Expected production outputs:

- `dist\NexusPCControl.exe`
- `dist\NexusPCControl_Setup.exe` (when Inno Setup 6/7 is installed)

The production build disables test-only CLI hooks and mock tools.

## Development and test build

Run `build-dev.bat` to build a separate local test executable and mock API server. This build enables test-only hooks and must never be redistributed as a production binary. From Git Bash, after the test build completes, the interactive E2E driver can be started with:

```bash
bash nexus-pc-control/tests/e2e.sh
```

The E2E driver includes interactive Windows UI steps. Run it only on a disposable test account or test machine, not on a PC with unsaved work.

## Build with GitHub Actions

1. Create a dedicated repository for this ZCode branch only.
2. Upload the contents of this folder to the repository root.
3. Open **Actions** and run **Build NexusPC ZCode (Windows x64)**, or push a change matching the workflow paths.
4. Download the `NexusPC-ZCode-Windows-x64` artifact from the successful workflow.

The workflow compiles a Release build with test tools and CLI hooks disabled. It creates a separate test build for DPAPI/mock checks and publishes only the production app and installer.

## First run

See [`README_RU.md`](README_RU.md) for the Russian end-user walkthrough. The app requires the user to create a bot with `@BotFather`, enter the token locally in the Telegram page, then pair the intended Telegram account from the Security page.

## Project layout

- `nexus-pc-control/src/main.cpp`, `app.*` — application lifecycle and app services.
- `nexus-pc-control/src/ui/` — Direct2D dashboard and Win32 input controls.
- `nexus-pc-control/src/bot.*`, `tgapi.*` — Telegram polling, pairing, commands and Bot API client.
- `nexus-pc-control/src/config.*` — DPAPI token storage and app configuration.
- `nexus-pc-control/src/sysmon.*`, `sysproc.*`, `screenshot.*`, `syspower.*`, `wol.*` — system features.
- `nexus-pc-control/tests/` — local mock server, smoke and E2E tests.
- `installer/NexusPCControl.iss` — Inno Setup installer.
- `.github/workflows/build-windows.yml` — Windows x64 CI.

## Documentation

- [`docs/BUILDING.md`](docs/BUILDING.md) — English build guide.
- [`SECURITY.md`](SECURITY.md) — vulnerability reporting and security boundaries.
- [`PRIVACY.md`](PRIVACY.md) — local data and network behaviour.
- [`docs/TECHNICAL_REVIEW_RU.md`](docs/TECHNICAL_REVIEW_RU.md) — Russian technical review.
- [`docs/BUILD_WINDOWS_RU.md`](docs/BUILD_WINDOWS_RU.md) — Russian build instructions.
- [`CHANGELOG.md`](CHANGELOG.md) — changes by version.
- [`CONTRIBUTING.md`](CONTRIBUTING.md) — contribution and review expectations.


## Interface 1.3.0

The sidebar now includes a dedicated Settings page. The Settings page offers persistent Navy, Black and White/Light themes and contains the existing application-behaviour toggles previously shown under Security. Dashboard usage bars animate smoothly when fresh measurements arrive, while the normal system polling interval remains unchanged. Wake-on-LAN copy now distinguishes configuration from sending a real Magic Packet.
