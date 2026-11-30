# Contributing

This repository is the standalone ZCode implementation. Keep it separate from the Claude branch; do not merge source files, UI code or build targets across the two implementations without a separately reviewed design decision.

## Safety requirements

- Do not add credentials, Telegram tokens, private chat IDs, personal logs or screenshots.
- Do not add arbitrary CMD/PowerShell execution, hidden monitoring, webcam or microphone access.
- Production Telegram traffic must use HTTPS to `api.telegram.org`.
- Any local HTTP endpoint must remain loopback-only and available solely in explicit test mode.
- Keep test CLI hooks and mock tools out of production Release builds.
- Keep explicit user confirmation for shutdown and restart.

## Validation

1. Run `build.bat` for production.
2. Run `build-dev.bat` for test-only tools.
3. Validate `bash -n nexus-pc-control/tests/e2e.sh`.
4. Run `nexus-pc-control/tests/mocktg_smoke.ps1` from PowerShell after building the mock target.
5. Complete `docs/TECHNICAL_REVIEW_RU.md` / the manual Windows checklist before a public binary release.

Document the exact Windows version, build command and test results in every pull request. Never label an unexecuted test as passing.
