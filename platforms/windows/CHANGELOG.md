## [1.7.0] - 2026-11-30 — diagnostics and log rotation

### Added
- Added a one-click redacted support report on the About page. It includes runtime health and system metrics but excludes tokens, Telegram IDs, installation IDs, host names, local paths and log contents.

### Fixed
- Enforced the 1 MiB log rotation threshold before each append; the previous one-shot check could miss later growth during a long-running session.
- Synchronized application, resource, manifest and installer version metadata.

### Validation
- Static source-contract audits are included. Native Windows compilation, installer creation, clipboard behavior and Windows 10/11 runtime tests remain required.

# Changelog

## [1.6.6] - 2026-11-30 — settings and memory hotfix

### Fixed
- Added a clipped, mouse-wheel scroll viewport to the Settings page for small windows and high-DPI displays.
- Replaced the arbitrary ±10% memory estimate with actual 60-second Working Set min/average/max measurements.
- Kept memory history in process memory only; Telegram and system-control behavior is unchanged.

### Validation
- Static optimization audit: 16/16 checks passed; release metadata audit: 34/34 checks passed.
- Native MSVC/MinGW build, Inno Setup packaging and Windows 10/11 runtime checks remain outstanding until run on Windows.

## [1.6.5] - 2026-11-30 — UI and monitoring efficiency

### Improved
- Reduced the periodic UI refresh timer from 500 ms to 1000 ms, matching the one-second system monitor cadence.
- Skipped periodic window invalidation while the main window is hidden or minimized; tray-state updates continue on their existing schedule.
- Consolidated CPU, RAM and uptime snapshot publication under one mutex acquisition in the monitor worker.
- Added persistent CPU/RAM sampling intervals (1/2/5 seconds) and network reachability checks (15/30/60 seconds), applied live without restarting the app.

### Preserved
- Telegram commands, callback IDs, pairing, notifications, tray actions, power-control flows, DPAPI storage and configuration format are unchanged.

### Validation
- Native MSVC/MinGW build, Inno Setup packaging and Windows 10/11 runtime checks remain outstanding until run on Windows.


## [1.6.2] - 2026-11-30 — maintenance and release metadata fix

### Fixed
- Corrected the numeric Windows resource `FILEVERSION` and `PRODUCTVERSION`, which were left at `1.3.0.0` even though the displayed string versions had advanced to `1.6.1.0`.
- Synchronized CMake, manifest, resource strings, installer metadata and Telegram User-Agent to `1.6.2`.

### Validation
- Added a release audit that explicitly compares numeric and string version metadata.
- Extended the existing importer validation with the Windows static release audit and an optional MinGW cross-build attempt. Native MSVC, Inno Setup and runtime checks remain outstanding.
- No Telegram command, pairing, notification or power-control behavior was intentionally changed in this maintenance update.
- GUI interaction and live Telegram behavior still require a manual Windows 10/11 runtime check.

## [1.6.1] - 2026-11-29

### Changed
- Replaced the crowded 13-action Telegram start keyboard with a compact home screen: Status, Diagnostics, Management, Notifications and Help.
- Added nested Diagnostics, Management, Notifications and Help pages with Back navigation; navigation edits the existing menu message instead of posting another message.
- Kept the existing text commands and callback actions; shutdown/restart still use the existing confirmation flow.
- Added a Back-to-menu row to CPU/RAM and lifecycle notification settings.

### Validation
- Added release source-contract checks for menu size/navigation and preserved command actions.
- Native Windows compilation, Inno Setup packaging and Telegram runtime validation remain pending on Windows.

## [1.6.0] - 2026-11-29

### Fixed
- Corrected the missing closing parenthesis in the CMake `project()` declaration discovered during the second source audit.
- Corrected Russian README version lineage and separated the 1.5.5 log-folder/installation-ID buttons from the 1.6.0 Telegram connection-test action.
- Updated GitHub Actions testing instructions to stop the immediately previous version (1.5.5) rather than referring to the older 1.3.0 baseline.
- Corrected authentication-error UI text so HTTP 404 is not mislabeled as HTTP 401.

### Improved
- Existing first-online Telegram notice now has explicit PC-online wording and includes Windows uptime.
- Failed Online delivery is retried with a 30-second minimum interval; reconnects do not duplicate a successfully delivered notice in the same process lifetime.

### Added
- Telegram connection test button on the About page.
- `BUILD_AND_INSTALL.bat` helper for production build and installer launch.
- Release notes shown by the Inno Setup wizard and installed alongside CHANGELOG.

### Changed
- Clarified that the PC-online notification requires NexusPC startup/autostart, Telegram connectivity, authorization, and enabled lifecycle notifications.
- Reconnects do not generate duplicate startup notifications after successful delivery.

### Preserved
- DPAPI token protection, pairing, existing commands, and configuration schema.

### Validation limitations
- Native Windows compilation, runtime GUI tests, and Inno Setup compilation must be run on Windows 10/11 x64; this environment does not provide the required Windows toolchain.

## [1.5.5] - 2026-11-29 — small UI utilities

- Added a one-click action on the About page to open the existing application log folder.
- Added a one-click action to copy the persistent installation ID. The ID is explicitly described as an identifier, not a credential.
- Kept the existing Telegram transport, pairing, notification, configuration schema, DPAPI storage, and system-control code unchanged.
- This is a source patch release. Windows-native compilation, GUI rendering, clipboard behavior, installer execution, and Telegram runtime still require verification on Windows.

## [1.5.0] - 2026-11-29 — device diagnostics and lifecycle notifications

- Based on the user-tested 1.3.0 source baseline; selectively brought in device identity, `/device`, `/disks`, and opt-in `/alerts` from the unverified 1.4.0 development snapshot.
- Added persistent installation GUID and per-user preference for startup/shutdown notifications (disabled by default).
- Added `/notifications` and a matching Telegram menu entry to view and toggle lifecycle notices.
- Sends a best-effort `NexusPC Online` notice after the first successful Bot API connection following app launch.
- Sends a best-effort `NexusPC Offline` notice only after Windows confirms machine shutdown/restart; ordinary user logoff is excluded.
- Added matching GUI settings for CPU/RAM alerts and lifecycle notifications.
- Added a short eased animation to GUI switches (knob travel and track color); retained the smooth dashboard bars and page transitions from 1.3.0.
- Bounded the shutdown send to a short timeout and isolated it from the main polling transport/background task joins.
- Updated app, installer, resource, manifest and Telegram User-Agent metadata to 1.5.0.
- Source review and static checks only in the current Linux build environment. A Windows-native compile, GUI launch, Telegram delivery and shutdown/restart runtime test remain required before calling 1.5.0 stable.

## [1.4.0] - development snapshot (not a stable release)

- Added device diagnostics, local disk reporting, and optional sustained CPU/RAM alerts.
- This snapshot was not confirmed by the user as tested; its features were selectively reviewed and carried into 1.5.0 on the 1.3.0 baseline.


## [1.3.0] - 2026-11-29 — themes, navigation and Wake-on-LAN polish

- Added a dedicated Settings page and moved the existing application-behaviour toggles out of Security without changing their callbacks.
- Added persistent Blue/Navy, Black and White/Light themes. Unknown or invalid stored theme values safely fall back to the Blue/Navy theme.
- Updated Direct2D palette colors, card dividers, progress tracks, button surfaces, toggles, and native edit-control colors for all three themes.
- Added short eased page transitions and smooth CPU/RAM/disk usage-bar interpolation. The 16 ms redraw timer is activated only while a transition or bar animation is needed; system polling cadence remains unchanged.
- Shortened and split the dashboard network explanation so it stays within its card at the supported minimum window size.
- Refined Wake-on-LAN instructions, corrected the MAC label to describe the target device, and clarified that the action sends a real Magic Packet.
- Updated application, installer, resource, manifest and Telegram user-agent version metadata to 1.3.0.
- Windows-native GUI rendering, theme persistence across relaunch, and Wake-on-LAN sending still require runtime validation on Windows.

## [1.2.9] - 2026-11-29 — dashboard visual refresh

- Refined the dark navy/cyan visual system, card depth, borders, typography hierarchy and button contrast.
- Added a clear dashboard heading and live monitoring status chip; increased default window size and minimum layout size so all three dashboard rows have room.
- Kept the dashboard metrics tied to existing thread-safe system snapshots; no Telegram, pairing, security, tray or power-control behavior was intentionally changed.
- Corrected numeric Windows file/product version metadata to 1.2.9.0 (the previous resource file had stale 1.2.7.0 numeric fields).
- Windows-native GUI rendering and interaction still require runtime validation on Windows.

## [1.2.8] - 2026-11-29 — dashboard information and visual refresh

- Refreshed the Direct2D dark palette with a restrained navy/cyan theme and clearer card contrast.
- Expanded the dashboard with system-drive capacity, computer name, logical processor count, cached process count, and agent/last-poll health.
- Process enumeration is cached for five seconds and is not performed on every paint.
- Existing Telegram, security, Wake-on-LAN, tray, and background-agent behavior is unchanged.

## [1.2.7] - 2026-11-29 — UI polish and diagnostics portability
- Updated the Telegram token visibility button in-place without rebuilding the widget tree; its label now reflects the current visibility state.
- Cleared the non-owning token-button pointer before widget-tree destruction to avoid stale references during page changes.
- Replaced secure-CRT-only formatting calls in logger, process output and crash diagnostics with standard `std::snprintf`/`std::swprintf` for MinGW portability.
- Clamped formatted log lengths before `WriteFile`, corrected SYSTEMTIME variadic argument types and made logger module labels null-safe.
- Guarded the token visibility action against a missing or destroyed edit HWND.

## [1.2.6] - 2026-11-29 — GUI stability
- Deferred page switching/rebuilds until button callbacks return; guarded nested modal loops against widget-tree destruction.
- Removed full widget-tree reconstruction from the periodic refresh path and cleared hover/pressed pointers before teardown.
- Increased CPU/RAM sampling to one second and UI refresh to 500 ms; added a short page transition.
- Added message-loop, window-procedure and unhandled-exception diagnostics, including a dedicated crash.log.
- Added a confirmed one-click entry to the standard Inno Setup uninstaller.

## [1.2.5] - 2026-11-29

### Windows build hotfix 1
- Inno Setup 6/7 detection now supports per-user installs under `%LOCALAPPDATA%\Programs` and custom paths recorded in Windows uninstall metadata; `INNO_SETUP_PATH` can explicitly point to `ISCC.exe` or its install directory.
- The MinGW link configuration continues to suppress WinLibs `default-manifest.o` through the project-local GCC specs file, avoiding the duplicate-manifest linker failure without renaming or modifying the shared toolchain.
- The app's own manifest now explicitly requests `asInvoker` and `longPathAware`, so standard-user execution and long-path support do not depend on the toolchain's default manifest.

### Reliability and safety fixes
- Production builds now ignore and do not persist the `testMode` config key; test mode is only read in separately compiled test builds.
- Failed Direct2D initialization destroys the partially created HWND before the owning MainWindow object is released, and WM_NCDESTROY clears GWLP_USERDATA.
- Pause now discards the in-flight long-poll batch and advances Telegram update offsets without executing commands; worker status updates cannot overwrite Paused, and Telegram connectivity is marked offline until resume.
- Stop/Restart invalidates pending shutdown/restart confirmation callbacks from the previous bot lifetime.
- Direct2D factories are created once, target-bound resources are released/recreated separately, target recovery is retried on later paints, and HRESULT failures are checked.
- Replaced undefined float type-punning in the brush cache key with clamped 8-bit channel conversion; failed brush/text-format creation is not cached.
- CPU sampling now skips failed samples, checks monotonic CPU counters, and compares process creation times to avoid unsigned underflow and PID-reuse mismatches.
- Startup no longer changes the Windows autostart registry from untrusted default settings after a config read/ACL failure; explicit user changes still synchronize HKCU\Run.
- MinGW RC compilation omits problematic include-directory arguments and uses generated RC paths with quoted absolute resource assets, including builds from directories containing spaces.
- Synchronized application/file metadata and Telegram user-agent to 1.2.5.
- CI now runs the mock Telegram end-to-end suite after the production and isolated test builds.

## [Unreleased] - portable Windows build
- Fixed Windows MinGW configuration by normalizing compiler and build-tool paths to CMake-safe forward slashes; stale RC compiler caches from earlier builds are automatically reset.
- Added a portable MinGW-w64 bootstrap with a pinned WinLibs archive and SHA-256 verification.
- The compiler cache is shared with the Claude project under `%LOCALAPPDATA%\NexusPC\toolchains`; no administrator rights or system PATH/registry changes are required.
- Replaced Visual-Studio-only build wrappers with PowerShell build drivers supporting MSVC, installed MinGW, and the portable MinGW toolchain.
- Added separate production/test build directories, EXE-only mode, clean mode, and Inno Setup 7/6 detection.

## [1.2.1] - 2026-11-29

- Installer now uses a product-specific install directory and Start Menu shortcuts so the ZCode and Claude editions can be installed side by side without overwriting shared documentation.
- Main window and About-page branding identify the ZCode edition explicitly.
- Local mock-server smoke test now defaults to the `build-test\bin` path produced by `build-dev.bat`.

### Security and reliability
- Hardened JSON parsing: reject raw control characters, duplicate keys and unpaired UTF-16 surrogates; CI now runs positive and negative parser vectors.
- Serialized Telegram-code pairing, desktop approval and access revocation to prevent competing authorization commits.
- Kept pairing failure limits per Telegram account, bounded the attempt table, and rejected stale/future Telegram messages.
- Preserved unreadable/corrupt existing configuration instead of silently treating it as a first run and overwriting it; damaged JSON is moved to a `.corrupt.*` backup when possible.
- Added exception-safe Winsock/COM worker cleanup and exception containment for background workers.
- Hardened WIC screenshot conversion, added a PNG/JPEG encoder self-test, and re-checks the captured desktop before encoding.
- Enforced the 10,000,000-byte Telegram photo limit, bounded HTTP response sizes, rejected incomplete responses and prevented credential-bearing redirects.
- Wiped temporary token, screenshot and multipart request buffers after use.
- Hardened an existing `config.json` file in addition to the parent directory; reparse-point config files are rejected and ACL failures stop config access.
- Restricted test config overrides to absolute local-drive paths so the directory creator cannot misinterpret UNC paths as relative paths.
- `/cancel` now cancels only a still-live shutdown/restart initiated by this process; unrelated Windows shutdown tasks are left untouched.
- Wiped the WIC colour-conversion staging buffer after PNG/JPEG encoding.
- Restricted `NEXUS_CONFIG_DIR` to dedicated named folders in test-only builds; production binaries ignore the override and cannot redirect ACL hardening to broad paths through an environment variable.
- Existing logs directory and rotated log files are checked and hardened as well; reparse-point paths are rejected.
- Bounded the local test mock server request body and rejects malformed/partial Content-Length payloads instead of allocating unbounded memory.

### Build and release
- Synchronized CMake, installer, Windows file metadata, manifest, About text and HTTP user-agent to 1.2.1.
- CI builds a production binary separately from the test binary, and includes DPAPI, WIC encoder and mock API smoke tests in the test build.
- Windows-native compilation, Inno Setup packaging and interactive desktop tests remain pending a successful Windows CI run.

All notable changes to the standalone ZCode implementation are listed here.

## [1.2.0] - 2026-11-29
- `/cancel` now invalidates unconfirmed shutdown/restart buttons so stale confirmations cannot remain active.
- CI mock server now returns an explicit empty `getWebhookInfo` response and smoke-tests it.
- Mock `getUpdates` now honors Telegram's `offset` and discards stale updates, so the E2E harness models update acknowledgement more accurately.
- E2E update IDs are monotonic in the order they are queued; the UI Automation helper is launched through Windows PowerShell explicitly.

### Security
- Kept test-only command-line hooks behind `NEXUS_ENABLE_TEST_CLI`, disabled by default and explicitly disabled for production builds.
- Added a read-only Telegram `getWebhookInfo` check and fail-closed behaviour if webhook state cannot be verified. NexusPC does not delete or overwrite an existing webhook.
- Bound desktop pairing approval to the exact pending request identity and timestamp; stale dialogs cannot approve or invalidate a newer request.
- Restricted Telegram callback actions to the paired account's private chat.

### Reliability and UI
- Added DPI-change handling for the Direct2D dashboard and embedded Win32 edit controls.
- Improved icon-label layout and navigation naming.
- Added separate production and development build scripts.
- Fixed the CMake project declaration and aligned the installer input with the staged `dist/` executable.
- Pointed the interactive E2E driver at the dedicated `build-test/` output created by `build-dev.bat`.
- Removed the per-user Run registry value during uninstall.

### CI and documentation
- Split the Windows workflow into a production Release build and an isolated test build.
- Added English repository documentation, privacy/security notes and an MIT license file.
- Updated version metadata to 1.2.0.

### Validation notes
- Shell syntax and repository/package consistency checks are performed locally.
- A native Windows compile, Inno Setup compile and interactive Windows E2E run are not claimed until the Windows workflow/manual checklist actually passes.
