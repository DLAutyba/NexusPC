# NexusPC Windows 1.6.2 — maintenance update

## Changes

- Corrected the Windows executable's numeric `FILEVERSION` and `PRODUCTVERSION` fields. They previously remained at `1.3.0.0` while the visible string metadata said `1.6.1.0`.
- Synchronized CMake, manifest, resource strings, installer metadata and the Telegram User-Agent to `1.6.2`.
- Added a static release check that fails if the numeric resource metadata drifts from the product version.
- Extended the existing importer validation to build Linux CLI+Qt6 and run tests; added a Windows metadata audit and optional MinGW cross-build attempt.

## Compatibility

This is a maintenance update over 1.6.1. Telegram commands, callback IDs, pairing, notification settings, shutdown/restart confirmation, tray behavior and configuration format are intentionally unchanged. Existing configuration and DPAPI-encrypted token storage remain in place.

## Validation status

The repository-import workflow runs the Windows metadata audit and attempts a MinGW cross-build. Native MSVC production build, test-only runtime, Inno Setup packaging and manual GUI, tray, pairing and live Telegram checks on Windows 10/11 remain outstanding.
