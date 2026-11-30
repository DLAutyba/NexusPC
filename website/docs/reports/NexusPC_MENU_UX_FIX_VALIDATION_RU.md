# NexusPC menu UX updates — validation report

## Release versions
- Windows: **1.6.1 source pre-release**
- Linux: **0.4.2 Beta source**

## Telegram menu design
Both versions now present the same compact home screen with exactly five entries: Status, Diagnostics, Management, Notifications and Help. Details are nested. Back navigation edits the existing message, and an idempotent `message is not modified` reply is not treated as a reason to create a duplicate menu. Existing text commands remain available. Shutdown and reboot retain their existing confirmation logic.

## Windows validation
- Static release/menu audit: 30/30.
- Workflow YAML parsed.
- The current environment does not have a Windows compiler/toolchain or Inno Setup. EXE, native GUI, installer and live Telegram E2E were not built/run.

## Linux validation
- GCC 14.2 and Clang 17 clean CLI builds succeeded.
- CTest 1/1 and config/filesystem smoke test passed on both compilers.
- GUI/systemd source audit 16/16; Telegram menu audit 11/11; security audit 18/18.
- Shell scripts and workflow YAML parsed.
- Qt6 Widgets is unavailable, so GUI compile/runtime was not tested. No live Telegram E2E or CachyOS/KDE/Wayland runtime test was performed.
- Existing Linux token storage remains config.json mode 0600 in a directory mode 0700, not encrypted.

## Release status
These are source candidates. Windows needs a native Windows CI/local build and installer test. Linux CLI is compiled, but GUI and target desktop validation remain outstanding.
