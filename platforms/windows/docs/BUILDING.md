# Building NexusPC ZCode

## Requirements

- Windows 10/11 x64.
- CMake 3.20+.
- Visual Studio 2022 Build Tools with **Desktop development with C++** and Windows SDK, or MinGW-w64 x64.
- 7-Zip for extracting the first-run portable compiler bundle (`winget install --id 7zip.7zip -e`).
- Inno Setup 6.3+ or 7 (installer only).
- Git Bash is optional for the interactive E2E shell driver.

## Production build

Run `build.bat` from the repository root. Visual Studio is preferred when installed. Otherwise, the script can download the pinned WinLibs GCC 16.2 x64 UCRT/SEH archive (about 105 MB), check its SHA-256, and unpack it to `%LOCALAPPDATA%\NexusPC\toolchains`. No administrator rights, system PATH changes or registry changes are required. The compiler is cached and shared with the Claude project under the same Windows account.

```powershell
.\build.bat
.\build.bat mingw
.\build.bat msvc
.\build.bat mingw -NoInstaller
.\build.bat mingw -NoBootstrap
```

`-NoBootstrap` prevents downloads. The production build uses its own CMake cache and disables `NEXUS_BUILD_TEST_TOOLS` and `NEXUS_ENABLE_TEST_CLI`. It stages `dist\NexusPCControl.exe`, then creates `dist\NexusPCControl_Setup.exe` when Inno Setup 6/7 is available.

## Test-only build

Run `build-dev.bat` to build a separate local test executable and mock API server. This build enables test-only hooks and must never be redistributed as a production binary. Toolchain can be selected explicitly:

```powershell
.\build-dev.bat
.\build-dev.bat mingw
.\build-dev.bat msvc
```

The test build uses its own CMake directory for the chosen compiler. From Git Bash, after the test build completes, the interactive E2E driver can be started with:

```bash
bash nexus-pc-control/tests/e2e.sh
```

Run interactive tests only in a disposable Windows account or test machine, not on a PC with unsaved work.

## GitHub Actions

1. Create a dedicated repository for this ZCode branch only.
2. Upload the contents of this folder to the repository root.
3. Open Actions and run `Build NexusPC ZCode (Windows x64)`.
4. Download the `NexusPC-ZCode-Windows-x64` artifact after a successful workflow.

The workflow creates two independent builds. Only the production executable and installer are uploaded.
