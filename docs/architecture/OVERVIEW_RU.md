# Архитектурный обзор NexusPC

## Общая модель

NexusPC — локальный агент на компьютере и ограниченный Telegram Bot API интерфейс. Текущие реализации Windows и Linux независимы и имеют отдельные процессы сборки/релиза.

## Компоненты

### Windows / ZCode 1.6.1

- C++20, Win32 GUI, Direct2D/DirectWrite dashboard.
- Tray agent, Telegram Bot API через HTTPS и WinHTTP.
- Token-at-rest storage через Windows DPAPI (`CurrentUser`) и ограниченный DACL.
- Один paired private Telegram account, локально инициируемое pairing с короткоживущим кодом и подтверждением.
- Нет произвольного CMD/PowerShell интерфейса.

### Linux 0.5.0 Beta

- C++20 CLI Telegram Bot API agent.
- Опциональный Qt 6 desktop dashboard.
- User-scoped systemd service; отдельный XDG autostart для GUI.
- Конфиг-файл ограничен правами `0600` в каталоге `0700`; Telegram token внутри JSON не зашифрован.
- Нет доступа к Telegram Desktop `tdata` или MTProto user session.

## Multi-device / Relay

Общий Relay пока не реализован. До него несколько независимых polling-агентов не должны использовать один Bot Token одновременно: Telegram может вернуть HTTP 409 polling conflict. Используй отдельный Bot Token на каждую установку.

Планируемая архитектура Relay предполагает один Telegram polling ingress и исходящие аутентифицированные соединения от агентов. Команды должны оставаться ограниченными allowlist-ом. Произвольный shell/PowerShell не является целью проекта.

## Статус проверки

См. platform README и отчёты. Статический аудит, сборка CLI и тесты исходников не равны успешной проверке GUI, установщика, реального Telegram API или перезагрузки на целевой ОС.
