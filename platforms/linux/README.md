# NexusPC Control for Linux 0.5.0 Beta

An independent Linux implementation in C++20. It consists of a CLI Telegram Bot API agent and an optional native Qt 6 desktop dashboard. It does not read Telegram Desktop data or use an MTProto user session.

## Telegram menu

`/start` opens a compact home screen with five entries. Diagnostics, Management, Notifications and Help are nested pages. Back navigation edits the existing Telegram message rather than posting a new one. Text commands and the nonce-based shutdown/reboot confirmation remain available.

## Features

- CPU, RAM, uptime, load, hostname, distribution, root-filesystem and process diagnostics.
- Telegram Bot API over HTTPS, one explicitly paired private Telegram account, and no shell/PowerShell execution interface.
- `/status`, `/resources`, `/device`, `/disks`, `/processes`, `/network`, `/alerts`, `/notifications`, `/screenshot`, `/lock`, `/shutdown`, `/restart`, `/cancel`, `/help`.
- Confirmed shutdown/reboot with an expiring confirmation and cancellable local timer.
- Optional sustained CPU/RAM alerts and best-effort startup / orderly systemd shutdown notifications.
- User-scoped systemd service with optional login autostart, optional XDG desktop autostart for the GUI, and config files restricted to mode `0600` in a `0700` directory.
- Dashboard journal viewer for diagnosing service startup, Telegram API errors and HTTP 409 polling conflicts.

## Build on Arch / CachyOS

```bash
sudo pacman -S --needed base-devel cmake pkgconf curl qt6-base
./linux/scripts/build.sh
```

The `build.sh` script builds the CLI and CTest suite. It also builds the Qt GUI when Qt 6 Widgets development files are detected. The GUI target is skipped otherwise.

## Configure and run

```bash
./build-linux/nexus-pc-control --configure
./build-linux/nexus-pc-control --check-config
./build-linux/nexus-pc-control --status
```

Then start the agent with `./build-linux/nexus-pc-control`. Send `/whoami` in a private chat with your new BotFather bot, stop the agent, and run `--configure` again with your Telegram user ID. Never share `config.json`: the token is stored in plaintext protected by filesystem permissions, not encrypted.

The agent starts at user login only after enabling its autostart checkbox in Settings. The GUI window has a separate autostart checkbox. Use a separate Bot Token for each computer until a shared Relay is implemented.

See [`START_HERE_CACHYOS_RU.md`](START_HERE_CACHYOS_RU.md) for a step-by-step CachyOS setup, and [`README_RU.md`](README_RU.md) for the full Russian feature and service notes. See [`docs/LINUX_BUILDING.md`](docs/LINUX_BUILDING.md) for build/test details.

## Verification status

The 0.5.0 CLI builds and its CTest, smoke and static security checks pass in Debian 13. The Qt GUI could not be compiled in the current build container because Qt 6 development files were unavailable. CachyOS runtime behavior, Telegram delivery, screenshot capture, locking and power operations still require validation on a target machine. This is a source Beta, not a fully validated binary release.
