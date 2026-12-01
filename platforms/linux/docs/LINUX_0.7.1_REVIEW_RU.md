# NexusPC Linux 0.7.1 — release review

## Changes
- Added Secret Service token storage through libsecret (`org.freedesktop.secrets`).
- Config JSON no longer serializes Bot Token. It stores ordinary settings and a backend marker only.
- Legacy 0.7.0 token migration follows write -> read-back equality check -> atomic JSON rewrite. On any failure before the rewrite, the old config remains intact.
- Added a read-only `--doctor` check for the Secret Service D-Bus endpoint; it does not read keyring contents or migrate secrets.
- GUI reads and writes config on a worker thread so the Qt event loop is not blocked by keyring operations.
- Local `--status` and `--processes` do not require a keyring.

## Storage behavior
- GNOME Keyring and KDE Wallet are supported through providers exposing the freedesktop.org Secret Service D-Bus API.
- No plaintext fallback is enabled. Missing, locked or inaccessible Secret Service produces an explicit error.
- The 0.7.0 `config.json` token is not deleted until the keyring value is read back and confirmed equal.

## Validation status
- Container build and non-keyring CLI checks are reported in `NexusPC_Linux_0.7.1_Validation_RU.md`.
- libsecret-backed compilation and real Secret Service D-Bus operations require a Linux desktop/build image with libsecret development files and an actual keyring provider.
- Qt6 GUI compilation/runtime requires Qt6 development files and a desktop session.
- No live Telegram API call is part of these tests.
