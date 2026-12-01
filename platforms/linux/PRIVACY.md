# Privacy Notes

NexusPC ZCode is intended to manage the computer on which it is installed. The Windows ZCode client and the separate Linux 0.4.2 Beta are independent source branches with different platform integrations.

## Local data

On Windows, the Telegram bot token is encrypted using Windows DPAPI for the current Windows user. Application settings and logs are stored locally under the user's application-data directory, protected by a Windows DACL. On Linux 0.7.1 Beta, the Telegram Bot Token is stored through the freedesktop.org Secret Service API using libsecret, backed by the desktop keyring provider (for example GNOME Keyring or KDE Wallet when it exposes `org.freedesktop.secrets`). The JSON config stores settings only and is protected with mode `0600` in a `0700` directory. If the Secret Service is unavailable or locked, token access fails explicitly; NexusPC does not silently fall back to plaintext storage. Existing 0.7.0 plaintext tokens are migrated only after keyring write and read-back verification. Do not commit local configuration or runtime directories to source control.

## Network traffic

The application makes outbound HTTPS requests to the official Telegram Bot API using the user's own bot token. No inbound port forwarding is required. The application does not contact a project-operated server. Linux Beta also uses local `/proc` and `statvfs` data for system metrics; it does not upload metrics until the paired user requests a Telegram command response.

## User-triggered features

System status, process information and screenshots are returned only in response to commands from the paired Telegram account. Screenshots are user-requested; the app does not capture webcam or microphone input.

## Responsibility

Treat the bot token as a password. Review the desktop before requesting a screenshot, because visible windows may contain private information. Revoke a token with `@BotFather` if it is exposed.
