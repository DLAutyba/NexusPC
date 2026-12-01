# NexusPC

Cross-platform local PC monitoring and constrained-control project using the Telegram Bot API.

NexusPC has separate Windows and Linux implementations. It is designed around an allowlist of supported operations, explicit pairing and confirmation for disruptive actions. It is not an unrestricted remote shell.

## Current source status — 1 December 2026

| Component | Current version | Status |
|---|---:|---|
| Windows / ZCode | 1.7.0 | Source pre-release |
| Linux | 0.7.1 | Beta |
| Protocol Kit | 0.2.1 | Contract draft; not a production Relay |

Windows 1.7.0 has recorded static/source checks, but native MSVC/MinGW builds, installer creation, GUI runtime and live Telegram end-to-end testing remain unverified in the validation environment.

Linux 0.7.1 includes Secret Service integration and a privacy-safe `--doctor` path. CTest and CLI smoke checks passed, but a production libsecret build, real GNOME Keyring/KDE Wallet D-Bus tests, Qt6 GUI runtime and live Telegram end-to-end testing remain unverified. It therefore remains Beta.

Protocol Kit 0.2.1 defines a contract draft only. It is not integrated into the desktop clients and does not provide a production Relay.

## Repository website

The existing NexusPC Project Hub website is stored in [`website/`](website/). It contains documentation, roadmap/history, a searchable archive browser and 50 downloadable ZIP packages, including the latest source packages.

For Cloudflare Pages Direct Upload, use the separate `NexusPC_Cloudflare_Pages_Existing_Site_Update_2026-12-01.zip` deployment bundle. Instructions are in [`website/docs/CLOUDFLARE_DIRECT_UPLOAD_RU.md`](website/docs/CLOUDFLARE_DIRECT_UPLOAD_RU.md).

## Security boundaries

- Use a separate Bot Token for each independent polling agent until a shared Relay is implemented. Multiple polling processes must not compete for the same token.
- Supported commands are allowlisted; do not expose arbitrary CMD, PowerShell or Bash execution.
- Disruptive actions require explicit confirmation where implemented.
- Windows secret storage uses DPAPI; Linux token storage is being moved to Secret Service.
- Pairing, device ACL, revocation, replay protection, rate limits and key rotation must be enforced by a future production Relay, not assumed from the Protocol Kit draft.

## Roadmap

The next validation steps are Windows 1.8.0, Linux 0.8.0, pre-Relay hardening and Protocol Kit transport evaluation. Linux Relay and multi-device milestones precede the Windows Relay client; Android/iOS/macOS clients are future work after the shared Relay/API is ready. These are roadmap targets, not released features.

See the current reports under [`website/docs/reports/`](website/docs/reports/) for version status, release plan, roadmap and source-review limitations.
