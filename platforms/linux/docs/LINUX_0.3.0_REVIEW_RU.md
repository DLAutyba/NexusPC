# NexusPC Linux 0.3.0 Beta — отчёт проверки

## Реально выполнено в текущем контейнере Debian 13 x86-64

- Чистая конфигурация CMake Release из исходников в отдельном пустом build-каталоге.
- Компиляция CLI-агента C++20 и JSON test binary прошла без ошибок.
- CTest: `1/1` passed.
- `linux/tests-smoke.sh`: PASS — CLI, создание конфигурации, права файла `0600`, права каталога `0700`, отсутствие токена в выводе, системные и процессные метрики.
- `linux/tests/security_static_audit.py`: `13/13` статических проверок прошли.
- `--version` и `--help` проверены.
- `ldd` для CLI не показал отсутствующих зависимостей.
- `cmake --install` в отдельный временный prefix установил CLI и лицензию; запуск установленного файла проверен.
- Shell-синтаксис build/install/uninstall/smoke scripts проверен.
- `systemd-analyze verify` проверил итоговый unit с существующим абсолютным путём к агенту.
- systemd unit скорректирован на `ProtectSystem=full`: профиль разрешает агенту сохранять переключатели `/alerts` и `/notifications` в пользовательском config.json при запуске как user service.
- После упаковки проверены ZIP CRC и SHA-256.

## GUI

- Qt 6 Widgets не установлен в текущей среде. CMake явно вывел `Qt 6 Widgets not found: GUI target disabled`.
- GUI исходник включает дашборд, Telegram-настройки, предупреждение о plaintext token, таблицу процессов и запуск/остановку CLI-агента.
- Добавлен отдельный скрипт `build-and-run-gui.sh`: он собирает и тестирует проект, затем запускает GUI; если Qt6 не найден, завершает работу с понятной ошибкой вместо заявления, что GUI запущен.
- Для полос CPU/RAM добавлена Qt property animation с OutCubic easing, 280 ms.
- Добавлен fade-переход страниц Qt GUI (190 ms, OutCubic).
- GUI target **не был скомпилирован или запущен** в этой среде. Установка `qt6-base` на CachyOS должна включить target при следующей локальной сборке, но это ещё не доказательство успешного runtime.

## Функциональность и ограничения

- Команды: `/status`, `/resources`, `/device`, `/disks`, `/processes`, `/network`, `/alerts`, `/notifications`, `/screenshot`, `/lock`, `/shutdown`, `/restart`, `/cancel`, `/help`.
- HTTPS только к `api.telegram.org`, TLS verify peer/host, redirect off, нет пользовательской Telegram/MTProto-сессии и cookies.
- Token хранится в `config.json` с правами `0600` в каталоге `0700`; это **не шифрование** и не защита от вредоносного процесса того же пользователя.
- Авторизация только по одному Telegram ID и только в личном чате. Один bot token нельзя одновременно опрашивать несколькими экземплярами.
- Online/Offline и ресурсные уведомления выключены по умолчанию. Offline best-effort при штатном systemd shutdown/reboot; при пропаже электричества сообщение отправить невозможно.
- `/shutdown`, `/restart`, lock и screenshot зависят от окружения и прав системы и требуют отдельного теста на CachyOS.

## Итог

CLI — собран и прошёл доступные автоматические проверки на Debian 13 x86-64. Это не проверка на CachyOS. GUI входит как исходный код и будет включён при сборке с Qt 6 Widgets, но на текущей машине не подтверждён. Архив является Beta source release, а не готовым исполняемым пакетом.
