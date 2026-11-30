# Privacy Notes

NexusPC ZCode is intended to manage the Windows computer on which it is installed.

## Local data

The Telegram bot token is encrypted using Windows DPAPI for the current Windows user. Application settings and logs are stored locally under the user's application-data directory, protected by a Windows DACL. Do not commit this directory to source control.

## Network traffic

The application makes outbound HTTPS requests to the official Telegram Bot API using the user's own bot token. No inbound port forwarding is required. The application does not contact a project-operated server.

## User-triggered features

System status, process information and screenshots are returned only in response to commands from the paired Telegram account. Screenshots are user-requested; the app does not capture webcam or microphone input. Optional lifecycle notices send the computer name and uptime on the first successful bot connection after app launch, and a short shutdown/restart notice after Windows confirms a machine power transition. These notices are disabled by default and sent only to the paired private chat. A normal user logoff is excluded.

## Responsibility

Treat the bot token as a password. Review the desktop before requesting a screenshot, because visible windows may contain private information. Revoke a token with `@BotFather` if it is exposed.
