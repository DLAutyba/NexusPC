# NexusPC Linux 0.5.0 Beta — проверка релизного архива

## Что добавлено
- Независимый автозапуск Telegram-агента через user systemd service.
- Независимый автозапуск Qt GUI через XDG desktop autostart (`QStandardPaths::ConfigLocation/autostart`).
- Автозапуск агента включается и стартует сразу через `systemctl --user enable --now`; выключение отключает будущие автозапуски, не останавливая службу в текущем сеансе.
- В Dashboard добавлена кнопка «Журнал агента»: последние 60 строк `journalctl` с возможностью копирования.
- Состояние «автозапуск включён, служба неактивна» показывается отдельно.
- Telegram API диагностика теперь разделяет transport, HTTP и API ошибки. Для HTTP 409 указывается причина: один Bot Token уже опрашивается другим процессом/ПК.
- Добавлена памятка: пока Relay не реализован, для Windows и Linux нужны отдельные Bot Token.

## Проверки Linux 0.5.0
- CLI CMake clean build, GCC 14.2: PASS.
- CTest: 1/1 PASS.
- CLI/config/filesystem/token-redaction smoke test: PASS.
- Security static audit: 18/18 PASS.
- Telegram menu audit: 11/11 PASS.
- GUI/systemd/autostart source audit: 23/23 PASS.
- Telegram recovery diagnostics audit: 7/7 PASS.
- Python test scripts compile: PASS.
- Shell syntax checks for installer and uninstaller: PASS.

## Ограничения
- Qt6 Widgets отсутствует в контейнере, поэтому Qt GUI не компилировался. 23/23 — это статический аудит исходников, не тест бинарного GUI.
- Telegram Bot API E2E не выполнялся.
- Физический reboot/login test на CachyOS/KDE Plasma не выполнялся.
- Автозапуск user systemd и GUI выполняется после входа пользователя в сессию, а не до авторизации в ОС.
- Уведомление Online/Offline дополнительно требует включить соответствующую настройку на вкладке Telegram.

## Windows 1.6.1 cross-check
- Статический release audit для Windows 1.6.1: 30/30 PASS.
- Windows EXE/installer и live Telegram E2E в этом окружении не собирались/не проверялись.

Статические аудиты подтверждают структуру и ожидаемые source-contracts, но не заменяют тестирование на целевых ОС.
