<div align="center">

# NexusPC

**A cross-platform local PC monitoring and control project.**

[![Repository validation](https://img.shields.io/github/actions/workflow/status/DLAutyba/NexusPC/repository-validation.yml?branch=main&label=repository%20validation)](https://github.com/DLAutyba/NexusPC/actions)
![Windows](https://img.shields.io/badge/Windows-1.6.1%20source%20pre--release-2563eb)
![Linux](https://img.shields.io/badge/Linux-0.5.0%20Beta-0891b2)
![License](https://img.shields.io/badge/license-MIT-64748b)

[Project website](https://nexusypc.pages.dev/) · [Documentation](website/index.html) · [Roadmap](ROADMAP_RU.md) · [Releases](https://github.com/DLAutyba/NexusPC/releases)

</div>

NexusPC is a local PC monitoring and constrained-control project that uses the **Telegram Bot API** as its remote interface. Windows and Linux are maintained as separate platform implementations. The repository keeps source trees, engineering documentation, validation notes, and a curated historical archive.

> **Current project status — 30 November 2026:** Windows ZCode 1.6.1 is a source pre-release. Linux 0.5.0 is a Beta source snapshot. These are not claimed to be fully validated stable releases. See the platform notes and validation reports for exact coverage and known gaps.

## Quick navigation

- **Public site:** <https://nexusypc.pages.dev/>
- **Windows source:** [`platforms/windows/`](platforms/windows/)
- **Linux source:** [`platforms/linux/`](platforms/linux/)
- **Architecture overview:** [`docs/architecture/OVERVIEW_RU.md`](docs/architecture/OVERVIEW_RU.md)
- **Current status and validation:** [`docs/STATUS_2026-11-30_RU.md`](docs/STATUS_2026-11-30_RU.md)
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
| Windows / ZCode | 1.6.1 | Source pre-release | Static audit completed; native Windows build, GUI runtime, installer, and live Telegram E2E still require target-system verification. |
| Linux | 0.5.0 | Beta source | CLI build and scripted checks completed; Qt6 GUI compilation and full target-system runtime remain unverified. |
| Claude GUI | 1.2.0 | Historical experiment | Preserved as a separate experimental branch in the archive; not merged into ZCode. |

Windows and Linux are independent codebases, not a single cross-platform binary.

## Repository layout

```text
platforms/       Current Windows and Linux source trees
website/         Static public site and 47 downloadable historical ZIPs
website-src/     Editable source inputs for the self-contained site
archive/         Historical registry, provenance notes, and checksums
reports/         Audit and validation documents
docs/            Architecture, status, and publishing documentation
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
- Linux 0.5.0 stores its token in a configuration file with restrictive filesystem permissions; it is not encrypted by the application.
- Until a shared Relay architecture exists, do not run multiple independent polling agents with the same Bot Token.
- The historical `NexusAPP.zip` bundle and unclassified `logs.zip` are excluded from public downloads.
- The 47 downloadable historical ZIPs are deduplicated by SHA-256; their original application version labels are preserved without inventing missing versions.

For automatic website deployment, connect this repository to a **new Cloudflare Pages project** using Git integration. Set production branch to `main`, leave the build command empty, and use `website` as the build output directory. Keep the existing Direct Upload site until the Git-integrated site has been tested. Full steps: [`docs/publishing/CLOUDFLARE_PAGES_GIT_SETUP_RU.md`](docs/publishing/CLOUDFLARE_PAGES_GIT_SETUP_RU.md).

## License

The repository-level license is MIT. Historical packages retain their own license notices where included. See [`LICENSE`](LICENSE).
