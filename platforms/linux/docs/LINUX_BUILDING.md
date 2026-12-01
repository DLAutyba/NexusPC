# Building NexusPC Control for Linux

## Supported build environment

- Linux with a working POSIX userland
- GCC 11+ or Clang 14+ with C++20
- CMake 3.20+
- pkg-config
- libcurl development package
- libsecret development package (`libsecret-1`) for Secret Service token storage
- Qt 6 Widgets development package (optional; required for the GUI target)

The first CI/local target is Linux x86-64. The code avoids architecture-specific instructions and is expected to compile on ARM64, but ARM64 has not yet been validated.

## Arch / CachyOS dependencies

```bash
sudo pacman -S --needed base-devel cmake pkgconf curl libsecret qt6-base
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

The smoke tests use a temporary HOME and do not require a live Secret Service provider. They verify that the binary refuses to save tokens when secure storage is unavailable and that no token is written to config.json. CTest also exercises JSON UTF-8 escaping/round-trip and duplicate-key rejection. No test contacts Telegram or executes system power commands.

## Install

```bash
./linux/scripts/install-user-service.sh
```

The script installs the binary under `~/.local/bin` by default and writes a systemd user unit. It deliberately does not enable the service until the operator configures a bot token and Telegram user ID.

## Network and secrets

The production Telegram endpoint is fixed to `https://api.telegram.org`; TLS certificate and hostname verification are enabled, and redirects are disabled. The bot token appears in the Bot API request path as required by Telegram's API, so HTTP requests are never logged. The Bot Token is stored through `libsecret` using the freedesktop.org Secret Service D-Bus API. GNOME Keyring and KDE Wallet providers that expose `org.freedesktop.secrets` can be used. The JSON config contains settings only and retains mode `0600` inside a `0700` directory. There is no automatic plaintext fallback: if the Secret Service is unavailable or locked, token save/load fails with an explicit error. On first startup after upgrading from 0.7.0, NexusPC writes the old token to the keyring, reads it back for verification, and only then atomically removes the plaintext field from `config.json`. `--doctor` does not read or migrate the token.
