# Building NexusPC Control for Linux

## Supported build environment

- Linux with a working POSIX userland
- GCC 11+ or Clang 14+ with C++20
- CMake 3.20+
- pkg-config
- libcurl development package
- Qt 6 Widgets development package (optional; required for the GUI target)

The first CI/local target is Linux x86-64. The code avoids architecture-specific instructions and is expected to compile on ARM64, but ARM64 has not yet been validated.

## Arch / CachyOS dependencies

```bash
sudo pacman -S --needed base-devel cmake pkgconf curl qt6-base
```

## Build

```bash
./linux/scripts/build.sh
```

Equivalent manual build:

```bash
cmake -S linux -B build-linux -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux --parallel
```

## Smoke test

```bash
./linux/tests-smoke.sh
```

The smoke test uses a temporary HOME directory and a dummy token. CTest also exercises JSON UTF-8 escaping/round-trip and duplicate-key rejection. No test contacts Telegram or executes system power commands.

## Install

```bash
./linux/scripts/install-user-service.sh
```

The script installs the binary under `~/.local/bin` by default and writes a systemd user unit. It deliberately does not enable the service until the operator configures a bot token and Telegram user ID.

## Network and secrets

The production Telegram endpoint is fixed to `https://api.telegram.org`; TLS certificate and hostname verification are enabled, and redirects are disabled. The bot token appears in the Bot API request path as required by Telegram's API, so HTTP requests are never logged. The current Beta stores the token in `config.json` with filesystem mode `0600` and a parent directory mode `0700`. This is access-control protection, not encryption. Secret Service integration is a follow-up task.
