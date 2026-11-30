# NexusPC — UI redesign and release review

Date: 2026-11-29

## Deliverables

### Claude 1.2.0
- ZIP: `NexusPC_Claude_1.2.0_ImbaUI.zip`
- Size: 147,666 bytes
- Files: 50
- SHA-256: `397174e00284676b0dcc9e5de29e823fe38aaacc793fd3ce3637a719ec4cfddd`
- C++ lexical checks: src/main.cpp (1265 lines), src/telegram.cpp (227 lines)
- XML manifests parsed: 1
- GitHub Actions YAML files parsed: 1

### ZCode 1.2.9
- ZIP: `NexusPC_ZCode_1.2.9_ImbaDashboard.zip`
- Size: 166,747 bytes
- Files: 65
- SHA-256: `d097ef8f2da1a05abe4ff5c0a041d0c55af7a4f44a1dbc38cc763d15eebe25e0`
- C++ lexical checks: nexus-pc-control/src/ui/window.cpp (2052 lines), nexus-pc-control/src/ui/d2d.h (97 lines), nexus-pc-control/src/tgapi.cpp (427 lines)
- XML manifests parsed: 1
- GitHub Actions YAML files parsed: 1

## Implemented changes

### Claude 1.2.0
- Replaced horizontal navigation with a vertical sidebar and branded control-center layout.
- Reworked dashboard geometry into two rows of metric cards plus a full-width status panel.
- Applied a consistent dark navy / blue / cyan palette, card accents and subtle shadows.
- Improved sidebar active state and focus behavior.
- Kept existing page handlers and backend integration paths in place.
- Updated CMake, installer and Windows resource version metadata to 1.2.0.
- Added Russian GUI redesign notes and manual verification checklist.

### ZCode 1.2.9
- Refined Direct2D color palette, card surfaces, shadows, dividers and button states.
- Added an overview heading, status chip, clearer CPU/RAM notes and a clearer Telegram/API distinction.
- Retained the additional system, disk and agent information cards from the dashboard update.
- Increased default and minimum window sizes to give the dashboard room.
- Corrected stale numeric Windows resource version metadata to 1.2.9.0.
- Updated changelog and Russian GUI stability/visual test notes.

## Validation performed
- ZIP CRC integrity and duplicate-entry checks passed.
- ZIP path traversal and build-output exclusion checks passed.
- C++ source lexical checks passed for the principal modified translation units/headers. This checks balanced delimiters and literals, not semantic compilation.
- XML application manifests parsed successfully.
- GitHub Actions YAML files parsed successfully.
- CMake configure/generate succeeded for both projects using a placeholder RC compiler in this Linux environment. This validates CMake generation only, not Windows resource compilation or linking.
- Installer script asset references and version metadata were checked statically.

## Not verified
- No native Windows C++ compilation was performed in this environment.
- No EXE was launched here; Direct2D/GDI appearance, DPI behavior, tray lifecycle, Telegram flow and uninstall behavior have not been runtime-tested.
- No Inno Setup installer was compiled here.
- The screenshots supplied by the user informed the design direction, but no actual render of these new builds was captured.

## Windows acceptance checklist
1. Build each project separately with `build.bat mingw -Clean`; do not run the two builds simultaneously because they share the local MinGW toolchain.
2. Launch each EXE and verify dashboard, navigation, Telegram settings, Security, WoL, Settings, tray icon, autostart and uninstall.
3. Test window resizing and display scaling at 100%, 125%, 150% and 200%.
4. In ZCode, perform at least 20 section switches, 10 Telegram page open/close cycles, minimize/restore and a disconnected-network test. Confirm the process remains in the tray and inspect crash logs if it exits.
5. In Claude, check all card labels/values for clipping and overlap, and confirm long text ellipsizes without painting over adjacent controls.
6. Compile both installers with the detected Inno Setup `ISCC.exe`, then install, upgrade and uninstall in a clean Windows test account.

## Build command
```powershell
 .\build.bat mingw -Clean
```
