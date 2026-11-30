# Security Policy

## Supported versions

Security fixes target the latest version in this repository. Older reviewed ZIPs and binaries should be treated as unsupported.

## Reporting

Use GitHub private vulnerability reporting when available. Do not publish working exploit steps in a public issue. Remove bot tokens, Telegram IDs, screenshots and logs containing private information before sharing a report.

## Security boundaries

- Telegram bot tokens are bearer credentials. Revoke a suspected exposed token through `@BotFather`.
- On Windows, token-at-rest protection uses DPAPI (`CurrentUser`) and the application-data directory is protected with a restricted DACL. Linux 0.4.2 Beta currently stores the token in a config file protected by mode `0600` inside a `0700` directory; this is filesystem access control, not encryption. Secret Service/keyring integration is not implemented in Linux Beta.
- Production connections are restricted to HTTPS `api.telegram.org`; HTTP loopback is reserved for tests.
- Existing webhooks are inspected but not modified or deleted.
- Only the paired account's private chat is authorised.
- The app intentionally has no general-purpose shell/PowerShell execution, webcam or microphone functionality.
- Shutdown and restart require fresh confirmation; callbacks are validated against the current pending action.
- Test-only CLI hooks must never be compiled into production artifacts.

DPAPI and ACLs do not protect against malware already running as the logged-in user. The current installer is not code-signed.
