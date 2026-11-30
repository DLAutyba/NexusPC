# Security Policy

## Reporting a vulnerability

Please do not publish working exploit steps, credentials, or personal diagnostic information in a public issue. Use GitHub's private vulnerability reporting / Security Advisories for this repository when available. If private reporting is not enabled, contact the repository maintainer through a private GitHub channel before sharing sensitive details.

## Never publish

- Telegram Bot API tokens or other bearer credentials.
- `config.json`, `.env`, local settings, or credential stores.
- Real Telegram user IDs, personal logs, machine identifiers tied to a person, or screenshots containing private information.
- Private keys, certificates, or access tokens.

## Security boundaries documented by the project

- The application intentionally has no arbitrary CMD/PowerShell execution interface.
- Telegram commands are limited to explicitly implemented actions.
- Only one paired private Telegram account is authorised in the current per-installation architecture.
- Disruptive shutdown/restart actions require explicit confirmation.
- The existing Windows implementation uses DPAPI for token-at-rest protection; this does not protect against malware running as the same Windows user.
- Linux 0.5.0 Beta restricts config directory/file permissions but stores the token as plaintext inside the protected config file. Do not mistake filesystem permissions for encryption.
- Before a shared Relay exists, separate independent polling agents must not share one Bot Token.

## Supported snapshots

Security fixes should target the current maintained source trees. Historical archives are preserved for provenance and are not necessarily supported.
