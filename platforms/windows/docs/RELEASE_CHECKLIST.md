# Release Checklist

- [ ] Run `build.bat` for production with test CLI and mock tools disabled.
- [ ] Build `build-dev.bat` separately and run DPAPI and mock-server smoke tests.
- [ ] Run `bash -n nexus-pc-control/tests/e2e.sh` and perform the interactive E2E run on a disposable Windows test account.
- [ ] Test startup, hide/restore, tray single/double click and recovery after Explorer restart.
- [ ] Test DPI transitions across monitors and at 100%, 150% and 200% scaling.
- [ ] Test webhook detection without changing existing webhook configuration.
- [ ] Test pairing expiry, wrong-code throttling, desktop approval and stale-dialog rejection.
- [ ] Test callback replay, private-chat enforcement and power-operation expiry/cancellation.
- [ ] Test install, upgrade, autostart and uninstall cleanup.
- [ ] Verify SHA-256 and signing status before publishing binaries.
- [ ] Update `CHANGELOG.md` and release notes.
