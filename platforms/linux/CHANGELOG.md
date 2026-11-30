# Changelog — NexusPC Control for Linux

## [0.5.0] - 2026-11-29

### Added
- Added independent GUI settings for starting the Telegram agent at user login through `systemd --user` and opening the Qt GUI through XDG desktop autostart.
- Enabling agent autostart also enables and starts the service immediately; disabling it prevents the next automatic start without killing the current service instance.
- Added a dashboard journal viewer for the last 60 lines of `nexuspc-control.service`, with a copy action.
- Added explicit UI status when systemd autostart is enabled but the agent is inactive.

### Fixed / diagnostics
- Improved Telegram API transport, HTTP status and API error logging without exposing the Bot Token or request URL.
- Expanded HTTP 409 Conflict guidance: one Bot Token cannot be polled simultaneously by Windows and Linux agents. Use one token per PC until the Relay is implemented. The agent keeps retrying so it can recover after the competing poller exits.
- Documented the post-reboot check path and separated agent autostart from GUI autostart and Online/Offline notifications.

### Validation limits
- CLI build, CTest, smoke tests, menu/security audits and GUI source-contract audits are run for this source package.
- Qt6 Widgets is unavailable in the release container; the modified Qt GUI is not claimed as compiled or runtime-verified here.
- No live Telegram Bot API E2E or actual reboot test is claimed.

### Versioning policy
- Linux remains on the 0.x line while reaching feature parity with Windows 1.x. Linux 1.0.0 is reserved for functional parity plus release stabilization. Multi-device Relay work remains a later milestone.

## [0.4.2] - 2026-11-29

### Changed
- Replaced the long `/start` command dump with a compact Telegram home menu: Status, Diagnostics, Management, Notifications and Help.
- Added nested Diagnostics, Management, Notifications and Help pages with Back navigation.
- Menu navigation edits the original Telegram message; if Telegram refuses to edit it, the agent sends a replacement menu message.
- Added callback routing to the existing Linux commands without duplicating command implementations.
- Added a Back-to-menu button to notification settings.
- Preserved private-chat authorization, command aliases, and the existing nonce-based shutdown/reboot confirmation.

### Validation
- Linux CLI clean build, CTest and smoke tests run for this source update.
- Qt6 GUI compile/runtime and live Telegram E2E remain pending on a target desktop.

## [0.4.0] - 2026-11-29

### Added
- GUI detects an installed user systemd service and starts/stops that service instead of launching a duplicate Telegram polling process.
- Dashboard can copy a local diagnostic summary that excludes Bot Token and Telegram ID.
- One-command source installer checks dependencies, optionally offers to install them after user confirmation, builds CLI and Qt6 GUI, runs tests, installs under `~/.local`, and installs the user unit without enabling or starting it automatically.
- Application documentation and CHANGELOG are installed with the application.

### Fixed
- Agent startup now retries transient DNS/network/Telegram API failures with interruptible exponential backoff (2–30 seconds) instead of exiting successfully and leaving the systemd service stopped.
- Invalid-token and permanent Bot API request errors stop with an explicit log message instead of retrying forever.
- Failed startup Online notification delivery is retried no more often than every 30 seconds; successful delivery is still sent once per process start.
- Corrected Russian README feature list so it does not incorrectly claim that the 0.3.1 GUI theme/refresh/animation settings are missing.
- Service unit generation now quotes and escapes the installed executable path, including paths with spaces and systemd-special characters.
- The installed desktop launcher now points to the exact GUI executable under the selected prefix instead of relying on the desktop session PATH.
- The service uninstall script removes the GUI binary, desktop launcher, and icon as well as the CLI agent and unit; user configuration is retained.
- GUI settings now explicitly warn that a running systemd-managed agent must be restarted before saved settings take effect.

### Changed
- GUI shows whether the agent runs as a systemd user service and asks whether to leave it running when the window closes.
- Lifecycle notification wording clarifies the Online event and штатное выключение.
- Diagnostic disk summary reports free/total capacity without unsigned arithmetic.
- `install-user-service.sh` delegates to the unified source installer and does not start a second agent automatically.

### Security / limitations
- Bot Token remains in config.json with mode 0600; Secret Service / libsecret migration is not included in this release.
- Qt6 GUI must be built and tested on a machine with Qt6 Widgets.

## [0.3.1] - 2026-11-29 — GUI preferences and graceful stop

- Added a separate application Settings page with persistent dark/light theme selection, refresh interval (1.2/2/5 seconds), and UI animation toggle.
- GUI-only preferences are stored through QSettings separately from the Telegram agent config and do not duplicate or migrate Bot Token data.
- Added graceful agent-stop handling: the GUI sends SIGTERM, waits asynchronously, and asks before force-killing a process that remains active after 15 seconds.
- Closing the GUI while the child agent is running now asks whether to stop the agent; the window remains open until the process exits or the user explicitly confirms a force stop.
- Existing CLI protocol, Telegram commands, configuration JSON, service unit, and credential storage are unchanged.
- Qt GUI compilation and runtime validation still require a Qt 6 development environment and a real desktop session; the current container did not initially provide Qt6 Widgets.

## [0.3.0] - 2026-11-29 — notifications and monitoring

- Added `/network` for active non-loopback local IPv4 interfaces; no external IP lookup.
- Added optional `/alerts` for sustained CPU/RAM load at or above 90% for at least 60 seconds, with recovery notices below 85%.
- Added optional `/notifications` for startup and best-effort systemd shutdown/reboot notices.
- Added corresponding GUI settings for lifecycle notifications and resource alerts.
- Added persistent config fields, defaulting both new notification features to off.
- Extended the user systemd unit stop timeout for a bounded final Telegram attempt.
- Fixed a Qt GUI compile error found during source review. CLI tests pass; Qt GUI compile and runtime are still unverified because Qt6 development files were unavailable in the build environment.
- Added eased 280 ms CPU/RAM progress-bar transitions and a 190 ms OutCubic page fade in the Qt dashboard. GUI source remains uncompiled in the current environment because Qt 6 development files are unavailable.
- Added `build-and-run-gui.sh` for one-command local build and launch, with a clear error if Qt 6 is missing.
- Adjusted the user systemd sandbox to keep the user config directory writable for saving Telegram notification toggles.

## [0.2.0] - 2026-11-29 — Qt GUI alpha

- Added the Qt 6 dashboard, Telegram configuration page and process diagnostics table.
- Added initial Telegram Bot API support, local metrics, process listing, screenshots and confirmed shutdown/restart flows.
- Stored the Bot API token in a user-only config file (`0600` in a `0700` directory); this was not encrypted.
- Classified as Alpha. The GUI binary was not built in the original environment.

## [0.1.0] - 2026-11-29 — CLI alpha

- Initial Linux command-line agent and source release.
- Initial support focused on system status, Telegram Bot API polling and safety checks.
