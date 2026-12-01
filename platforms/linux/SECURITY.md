# Security Policy

## Supported versions

Security fixes target the latest version in this repository. Older reviewed ZIPs and binaries should be treated as unsupported.

## Reporting

Use GitHub private vulnerability reporting when available. Do not publish working exploit steps in a public issue. Remove bot tokens, Telegram IDs, screenshots and logs containing private information before sharing a report.

## Security boundaries

- Telegram bot tokens are bearer credentials. Revoke a suspected exposed token through `@BotFather`.
- On Windows, token-at-rest protection uses DPAPI (`CurrentUser`) and the application-data directory is protected with a restricted DACL. Linux 0.7.1 stores the Telegram Bot Token through libsecret and the freedesktop.org Secret Service API. The config file contains settings only. A missing or locked provider causes an explicit error; there is no automatic plaintext fallback. Migration from the 0.7.0 token field verifies the keyring copy before atomically removing the plaintext field.
- Production connections are restricted to HTTPS `api.telegram.org`; HTTP loopback is reserved for tests.
- Existing webhooks are inspected but not modified or deleted.
- Only the paired account's private chat is authorised.
- The app intentionally has no general-purpose shell/PowerShell execution, webcam or microphone functionality.
- Shutdown and restart require fresh confirmation; callbacks are validated against the current pending action.
- Test-only CLI hooks must never be compiled into production artifacts.

DPAPI and ACLs do not protect against malware already running as the logged-in user. The current installer is not code-signed.
