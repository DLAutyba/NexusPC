# NexusPC — повторная проверка двух обновлённых исходных архивов

Дата проверки: 29.11.2026

## Итог

Подготовлены две отдельные исправленные ветки. Готовых Windows EXE/Setup в этих ZIP нет: в текущей среде отсутствуют Windows SDK/resource compiler и MinGW cross-toolchain. Попытка CMake configure обоих проектов останавливается на `No CMAKE_RC_COMPILER could be found`; это ограничение текущей среды, а не успешная или неуспешная компиляция самого C++ кода.

В каждый архив добавлен `/.github/workflows/build-windows.yml` и `BUILD_WINDOWS_RU.md`. Workflow собирает x64 Release на Windows runner и загружает EXE/установщик как artifact. Workflow YAML проверен парсером, но сам GitHub Actions workflow здесь не запускался.

## Проверки, выполненные здесь

| Проверка | Claude GUI | ZCode Fixed |
|---|---:|---:|
| ZIP проходит `unzip -t` | PASS | PASS |
| Workflow YAML разбирается | PASS | PASS |
| Готовый EXE в ZIP | Нет | Нет |
| CMake configure на этой Linux-среде | Заблокирован отсутствием RC compiler | Заблокирован отсутствием RC compiler |
| Windows компиляция / запуск | Не выполнялись | Не выполнялись |
| Inno Setup installer | Не собирался | Не собирался |
| E2E на Windows | Не выполнялся | Не выполнялся |

Дополнительно для ZCode:
- `bash -n` проходит для `tests/e2e.sh`.
- В исходниках нет прежних постоянных callback-ID `sd_yes` / `rs_yes`.
- В `src/` не осталось вызовов `.detach()`.
- Удалён старый абсолютный путь разработчика из кода и тестов.
- E2E завершает только PID процессов, которые запустил сам тест; глобального `taskkill /IM` больше нет.

Дополнительно для Claude:
- Исправлен CMake resource input: теперь компилируется `resources/manifest.rc`, который встраивает Windows manifest. Ранее MSVC-ветка добавляла сам XML `.manifest`, а RC-файл использовался только в else-ветке. Это было неправильным для MSVC сборки.
- Добавлен `.gitignore` для build/dist/CMake артефактов.

## Получение EXE

В каждом архиве находится своя инструкция `BUILD_WINDOWS_RU.md`. Нужен отдельный private GitHub repository для каждой версии. Загрузить нужно **содержимое корневой папки проекта**, включая скрытую папку `.github`, в корень репозитория; затем открыть Actions, вручную запустить workflow и скачать появившийся artifact.

Claude artifact: `NexusPC.exe`, `NexusPC_Setup.exe`.

ZCode artifact: `NexusPCControl.exe`, `mocktg.exe` (только тестовый инструмент), `NexusPCControl_Setup.exe`.

Не добавляйте в репозиторий реальный Telegram Bot Token, пользовательский config или логи с секретами. Держите репозитории приватными.

## SHA-256

- `NexusPC_Claude_GUI_updated.zip`: `3d10725f91c42e98ff8575cfbc2fe17dbd3dca2b6937f6fdf9686ff294707f41`
- `NexusPC_ZCode_fixed_sources.zip`: `ec266fe6e3f1fe05d956f20952d9bd677fac3d63c43cbe57f567ee3285b23d13`

## Важное ограничение

Статическая проверка не заменяет сборку и тестирование на Windows. Не устанавливайте приложение и не вводите в него основной Telegram bot token, пока соответствующий Windows build не будет успешно собран и проверен на отдельном тестовом боте.
