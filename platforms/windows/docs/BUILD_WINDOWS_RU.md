# Сборка NexusPC ZCode 1.7.0 на Windows

## Production-сборка 1.7.0

Для Windows 10/11 x64 нужны CMake 3.20+, 7-Zip и C++ toolchain. Если Visual Studio 2022 с компонентом Desktop development with C++ не установлена, скрипт предложит скачать переносной MinGW-w64 WinLibs (примерно 105 МБ в архиве), проверит SHA-256 и распакует его в `%LOCALAPPDATA%\NexusPC\toolchains`. Системный PATH и реестр не меняются.

1. Установи CMake и 7-Zip, если их ещё нет:

   ```powershell
   winget install --id Kitware.CMake -e
   winget install --id 7zip.7zip -e
   ```

2. MinGW-w64 можно не устанавливать вручную: `build.bat` предложит скачать и подготовит переносной toolchain автоматически. При запрете загрузок (`-NoBootstrap`) уже установленный MinGW должен включать `g++.exe`, `windres.exe` и Ninja или `mingw32-make.exe`.
3. Inno Setup 6/7 нужен только для создания `NexusPCControl_Setup.exe`. Без него скрипт всё равно соберёт `NexusPCControl.exe`.
4. Запусти `.\build.bat` из корня проекта в PowerShell. Если появился запрос bootstrap MinGW, ответь `Y`.

Команды:

```powershell
.\build.bat auto
.\build.bat mingw
.\build.bat msvc
.\build.bat mingw -NoInstaller
.\build.bat mingw -NoBootstrap
```

`-NoBootstrap` запрещает скачивать компилятор. Для инсталлятора подходит Inno Setup 7 или 6. Если ISCC не найден, EXE всё равно будет собран.

## Отдельная тестовая сборка

`build-dev.bat` создаёт отдельную тестовую сборку с включёнными test-only CLI-хуками и mock Telegram API. Её нельзя распространять как обычный релиз.

```powershell
.\build-dev.bat
.\build-dev.bat mingw
.\build-dev.bat msvc
```

Интерактивный E2E-скрипт запускается из Git Bash:

```bash
bash nexus-pc-control/tests/e2e.sh
```

Запускай интерактивные тесты только в тестовой учётной записи или на отдельном ПК.

## GitHub Actions

Workflow `.github/workflows/build-windows.yml` по-прежнему собирает production и test builds на Windows runner и публикует только production EXE и установщик. Это альтернатива локальной сборке.
