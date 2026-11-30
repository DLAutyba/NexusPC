# Сборка NexusPC ZCode на Windows

## Production-сборка

Для Windows 10/11 x64 нужны CMake 3.20+ и 7-Zip. Visual Studio не обязательна. Если в системе нет Visual Studio C++ или MinGW, скрипт сам предложит скачать переносной MinGW-w64 WinLibs (примерно 105 МБ в архиве), проверит SHA-256 и распакует его в `%LOCALAPPDATA%\NexusPC\toolchains`. Папка общая для Claude- и ZCode-проектов. Системный PATH, реестр и глобальную установку Windows скрипт не меняет.

1. Установи только 7-Zip с <https://www.7-zip.org/> или командой `winget install --id 7zip.7zip -e`. CMake у тебя уже установлен, Inno Setup 7 тоже; Visual Studio скачивать не нужно.
2. Запусти `.\build.bat` из корня проекта в PowerShell.
3. На запрос о скачивании компилятора ответь `Y`.
4. После успешной сборки появятся `dist\NexusPCControl.exe` и (если найден Inno Setup 7/6) `dist\NexusPCControl_Setup.exe`.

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
