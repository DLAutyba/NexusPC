# NexusPC Control for Linux 0.7.1 Beta

An independent Linux implementation in C++20. It consists of a CLI Telegram Bot API agent and an optional native Qt 6 desktop dashboard. It does not read Telegram Desktop data or use an MTProto user session.

## Telegram menu

`/start` opens a compact home screen with five entries. Diagnostics, Management, Notifications and Help are nested pages. Back navigation edits the existing Telegram message rather than posting a new one. Text commands and the nonce-based shutdown/reboot confirmation remain available.

## Features

- CPU, RAM, uptime, load, hostname, distribution, root-filesystem and process diagnostics. The dashboard includes dedicated CPU/RAM/root-disk cards, 1/5/15-minute load averages, logical CPU count, local IPv4 and a visible refresh time. GUI process-list sampling, passive systemd polling and the initial systemd state lookup run outside the Qt event loop. The Settings page reports separate GUI/agent RSS, their summed RSS, and measured rolling 60-second min/average/max values; summed RSS may count shared pages more than once.
- Telegram Bot API over HTTPS, one explicitly paired private Telegram account, and no shell/PowerShell execution interface.
- `/status`, `/resources`, `/device`, `/disks`, `/processes`, `/network`, `/alerts`, `/notifications`, `/screenshot`, `/lock`, `/shutdown`, `/restart`, `/cancel`, `/help`.
- Confirmed shutdown/reboot with an expiring confirmation and cancellable local timer.
- Optional sustained CPU/RAM alerts and best-effort startup / orderly systemd shutdown notifications.
- User-scoped systemd service with optional login autostart, optional XDG desktop autostart for the GUI, and config files restricted to mode `0600` in a `0700` directory.
- Dashboard journal viewer for diagnosing service startup, Telegram API errors and HTTP 409 polling conflicts.

## Build on Arch / CachyOS

```bash
sudo pacman -S --needed base-devel cmake pkgconf curl libsecret qt6-base
./linux/scripts/build.sh
```

The `build.sh` script builds the CLI and CTest suite, including system snapshot/formatting coverage. It also builds the Qt GUI when Qt 6 Widgets development files are detected. The GUI target is skipped otherwise.

## Configure and run

```bash
./build-linux/nexus-pc-control --configure
./build-linux/nexus-pc-control --check-config
./build-linux/nexus-pc-control --status
```

Then start the agent with `./build-linux/nexus-pc-control`. Send `/whoami` in a private chat with your new BotFather bot, stop the agent, and run `--configure` again with your Telegram user ID. Never share `config.json`: it contains settings only. The Bot Token is stored in the desktop Secret Service through libsecret; no plaintext fallback is used.

The agent starts at user login only after enabling its autostart checkbox in Settings. The GUI window has a separate autostart checkbox. Use a separate Bot Token for each computer until a shared Relay is implemented.

See [`START_HERE_CACHYOS_RU.md`](START_HERE_CACHYOS_RU.md) for a step-by-step CachyOS setup, and [`README_RU.md`](README_RU.md) for the full Russian feature and service notes. See [`docs/LINUX_BUILDING.md`](docs/LINUX_BUILDING.md) for build/test details.

## Verification status

The source build script runs CLI compilation, CTest, smoke checks and source-contract audits. In the current validation environment, libsecret development files and Qt 6 Widgets development files are unavailable. The no-libsecret fallback build can validate local-only commands and the explicit refusal to store a token, but it does not compile or exercise the production Secret Service backend. The Qt GUI binary is not compiled here. CachyOS/KDE runtime behavior, live Telegram delivery, screenshot capture, locking and power operations still require target-machine validation. This remains a source Beta candidate, not a stable release.

## Secret storage

Linux uses the freedesktop.org Secret Service API via `libsecret` (development package required for production builds). GNOME Keyring and KDE Wallet providers exposing `org.freedesktop.secrets` are supported. The first run after upgrading from 0.7.0 migrates the old plaintext token only after a successful keyring write and read-back verification. If the service is missing or locked, NexusPC reports an error and does not silently write the token to JSON.

## 0.7.1 validation status

The 0.7.1 local CLI build, CTest tests, CLI smoke and source audits are run by `linux/scripts/build.sh`. Qt 6 Widgets development files may be unavailable in some environments, in which case the GUI target is skipped. The production installer requires both libsecret and Qt 6 Widgets; this container did not have those development packages, so the real keyring backend and GUI were not compiled here.

## Diagnostics in 0.7.1

Run `nexus-pc-control --doctor` for a non-mutating local check of config ownership/modes, Secret Service D-Bus availability, libcurl TLS/HTTPS support and the single-instance lock. It does not read keyring contents, migrate tokens, write files, send requests to Telegram, or print the token or Telegram ID.
