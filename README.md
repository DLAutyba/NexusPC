<div align="center">

# NexusPC

**A cross-platform local PC monitoring and constrained-control project.**

[![Repository import and validation](https://img.shields.io/github/actions/workflow/status/DLAutyba/NexusPC/import-nexuspc-archive.yml?branch=main&label=repository%20sync)](https://github.com/DLAutyba/NexusPC/actions)
![Windows](https://img.shields.io/badge/Windows-1.7.0%20source%20pre--release-2563eb)
![Linux](https://img.shields.io/badge/Linux-0.7.1%20Beta-0891b2)
![Protocol Kit](https://img.shields.io/badge/Protocol%20Kit-0.2.1%20draft-64748b)
![License](https://img.shields.io/badge/license-MIT-64748b)

[Project website](https://nexusypc.pages.dev/) · [Documentation](website/index.html) · [Roadmap](ROADMAP_RU.md) · [Releases](https://github.com/DLAutyba/NexusPC/releases)

</div>

NexusPC is a local PC monitoring and constrained-control project that uses the **Telegram Bot API** as its remote interface. Windows and Linux are maintained as separate platform implementations. The repository keeps source trees, engineering documentation, validation notes, and a curated historical archive.

> **Current project status — 1 December 2026:** Windows ZCode 1.7.0 is a source pre-release; Linux 0.7.1 is Beta source. Protocol Kit 0.2.1 is a contract draft, not a production Relay. None of these labels imply a fully validated stable binary release.

## Quick navigation

- **Public site:** <https://nexusypc.pages.dev/>
- **Windows 1.7.0 source:** [`platforms/windows/`](platforms/windows/) · [download ZIP](https://github.com/DLAutyba/NexusPC/raw/refs/heads/main/website/archive/windows/releases/1.7.0/NexusPC_Windows_1.7.0_Source.zip)
- **Linux 0.7.1 source:** [`platforms/linux/`](platforms/linux/) · [download ZIP](https://github.com/DLAutyba/NexusPC/raw/refs/heads/main/website/archive/linux/releases/0.7.1/NexusPC_Linux_0.7.1_Source.zip)
- **Linux release package:** [source + validation report + checksums](https://github.com/DLAutyba/NexusPC/raw/refs/heads/main/website/archive/linux/releases/0.7.1/NexusPC_Linux_0.7.1_Release_Package.zip)
- **Architecture overview:** [`docs/architecture/OVERVIEW_RU.md`](docs/architecture/OVERVIEW_RU.md)
- **Current status and validation:** [`docs/STATUS_2026-12-01_RU.md`](docs/STATUS_2026-12-01_RU.md)
- **Release plan:** [`docs/RELEASE_PLAN_2026-12-01_RU.md`](docs/RELEASE_PLAN_2026-12-01_RU.md)
- **Historical archive registry:** [`archive/ARCHIVE_REGISTRY_RU.md`](archive/ARCHIVE_REGISTRY_RU.md)
- **Security policy:** [`SECURITY.md`](SECURITY.md)
- **Russian overview:** [`README_RU.md`](README_RU.md)

## What NexusPC is designed to do

- Show selected local system information such as CPU, memory, storage, uptime, and agent status.
- Provide a narrow set of commands and notifications through the Telegram Bot API.
- Pair an installation with one explicitly authorised private Telegram account.
- Require confirmation for disruptive actions such as shutdown or restart.
- Keep remote functionality allowlisted instead of exposing an arbitrary command shell.

NexusPC is **not** a general-purpose remote shell. It does not use Telegram Desktop `tdata`, MTProto user sessions, or webcam/microphone capture.

## Platform status

| Track | Snapshot | Status | Notes |
|---|---:|---|---|
| Windows / ZCode | 1.7.0 | Source pre-release | Static source checks: support report/metadata 12/12, extended regression 34/34, log rotation 5/5, monitoring/UI 18/18. Native MSVC/MinGW builds, installer, GUI runtime, Windows 10/11 behavior, and live Telegram E2E remain unverified. |
| Linux | 0.7.1 | Beta source | CTest 2/2, CLI smoke and 130 static/source checks passed. Production libsecret build, real GNOME Keyring/KDE Wallet D-Bus tests, Qt6 GUI runtime, and live Telegram E2E remain unverified. |
| Protocol Kit | 0.2.1 | Contract draft | JSON schemas and fixtures only; transport is not selected. No production Relay or connected desktop clients. |
| Claude GUI | 1.2.0 | Historical experiment | Preserved as a separate experimental branch in the archive; not merged into ZCode. |

Windows and Linux are independent codebases, not a single cross-platform binary.

## Repository layout

```text
platforms/       Current Windows 1.7.0 and Linux 0.7.1 source trees
website/         Static public site and 50 downloadable source/history packages
website-src/     Editable source inputs for the self-contained site
archive/         Historical registry, provenance notes, and checksums
docs/            Architecture, status, release plan, and publishing documentation
scripts/         Website builder and repository validation
.github/         CI workflow, issue templates, and PR template
```

The deployable site is `website/index.html`. It is generated from `website-src/` and bundles its CSS, data, and JavaScript into one HTML document. Archive downloads and report links are stored below `website/`.

## Build and verification

Repository-level checks (Python 3.10+):

```powershell
python scripts/build_website.py --check
python scripts/validate_repository.py
```

These checks validate generated-site freshness, archive paths, ZIP CRC integrity, SHA-256 values, and selected secret patterns. They do **not** replace native compilation, GUI/runtime testing on Windows or Linux, installer testing, or live Telegram end-to-end testing.

Use the platform-specific instructions before building an agent:

- Windows: [`platforms/windows/README.md`](platforms/windows/README.md)
- Linux: [`platforms/linux/README.md`](platforms/linux/README.md)

## Security and deployment notes

- Never commit Telegram Bot Tokens, real Telegram IDs, personal logs, `config.json`, private keys, or screenshots containing personal information.
- Windows stores its token with DPAPI for the current Windows user; this does not protect against malware running as that same user.
- Linux 0.7.1 uses freedesktop Secret Service through libsecret for the Bot Token. There is no plaintext fallback; if the keyring is unavailable or locked, token operations fail explicitly. A failed migration keeps the legacy config intact.
- Until a shared Relay architecture exists, do not run multiple independent polling agents with the same Bot Token.
- Supported commands are allowlisted; arbitrary CMD, PowerShell, or Bash execution is not exposed.
- The historical `NexusAPP.zip` bundle and unclassified `logs.zip` are excluded from public downloads.
- The public site contains 47 historical packages plus three current Windows/Linux packages; downloadable payloads are SHA-256 checked.

For automatic website deployment, connect this repository to a **new Cloudflare Pages project** using Git integration. Set production branch to `main`, leave the build command empty, and use `website` as the build output directory. Keep the existing Direct Upload site until the Git-integrated site has been tested. Full steps: [`docs/publishing/CLOUDFLARE_PAGES_GIT_SETUP_RU.md`](docs/publishing/CLOUDFLARE_PAGES_GIT_SETUP_RU.md).

## License

The repository-level license is MIT. Historical packages retain their own license notices where included. See [`LICENSE`](LICENSE).
