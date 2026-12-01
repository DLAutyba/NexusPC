# Архитектурный обзор NexusPC

## Общая модель

NexusPC — локальный агент на компьютере и ограниченный Telegram Bot API интерфейс. Текущие реализации Windows и Linux независимы и имеют отдельные процессы сборки и релиза.

## Компоненты

### Windows / ZCode 1.7.0

- C++20, Win32 GUI, Direct2D/DirectWrite dashboard.
- Tray agent, Telegram Bot API через HTTPS и WinHTTP.
- Token-at-rest storage через Windows DPAPI (`CurrentUser`) и ограниченный DACL.
- Один paired private Telegram account, локально инициируемое pairing с короткоживущим кодом и подтверждением.
- Redacted support report и ротация журнала до 1 MiB перед записью.
- Нет произвольного CMD/PowerShell интерфейса.

### Linux 0.7.1 Beta

- C++20 CLI Telegram Bot API agent и дополнительный Qt 6 dashboard.
- User-scoped systemd service и отдельный XDG autostart для GUI.
- Хранение Bot Token через freedesktop Secret Service (`libsecret`); plaintext fallback отсутствует.
- Миграция старого plaintext-токена требует успешной записи в keyring и контрольного чтения до очистки config. При ошибке legacy config сохраняется.
- `--doctor` проверяет доступность Secret Service и локальные условия без чтения секретов.

### Protocol Kit 0.2.1

Contract draft с JSON schemas и fixtures. Транспорт не выбран; production Relay, Telegram adapter и подключённые desktop-клиенты отсутствуют. Draft не заменяет runtime-аутентификацию или server-side ACL.

## Multi-device / Relay

Общий Relay пока не реализован. До него несколько независимых polling-агентов не должны использовать один Bot Token одновременно: Telegram может вернуть HTTP 409 polling conflict. Используй отдельный Bot Token на каждую установку.

Планируемая архитектура Relay предполагает один Telegram polling ingress и исходящие аутентифицированные соединения от агентов. Команды должны оставаться ограниченными allowlist-ом. Произвольный shell/PowerShell не является целью проекта.

## Статус проверки

См. [текущий статус](../STATUS_2026-12-01_RU.md), платформенные README и [обзор исходников](../SOURCE_REVIEW_2026-12-01_RU.md). Статический аудит, сборка CLI и тесты исходников не равны успешной проверке GUI, установщика, реального Telegram API или перезагрузки на целевой ОС.
