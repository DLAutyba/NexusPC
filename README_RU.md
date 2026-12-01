# NexusPC

Кроссплатформенный проект локального мониторинга и ограниченного управления ПК через Telegram Bot API.

У NexusPC отдельные реализации для Windows и Linux. Архитектура строится вокруг списка разрешённых действий, явного сопряжения и подтверждений для потенциально disruptive-действий. Это не удалённая оболочка с произвольным CMD, PowerShell или Bash.

## Текущее состояние — 1 декабря 2026

| Компонент | Версия | Статус |
|---|---:|---|
| Windows / ZCode | 1.7.0 | Source pre-release |
| Linux | 0.7.1 | Beta |
| Protocol Kit | 0.2.1 | Черновик контракта, не production Relay |

Для Windows 1.7.0 зафиксированы статические проверки исходников. Нативные сборки MSVC/MinGW, создание установщика, запуск GUI и live Telegram E2E в проверочной среде пока не подтверждены.

Linux 0.7.1 включает интеграцию Secret Service и диагностический режим `--doctor`. CTest и CLI smoke прошли, но production-сборка libsecret, реальные D-Bus-проверки GNOME Keyring/KDE Wallet, Qt6 GUI runtime и live Telegram E2E ещё не подтверждены. Поэтому ветка остаётся Beta.

Protocol Kit 0.2.1 — только черновик контракта. Он не подключён к desktop-клиентам и не является готовым Relay.

## Сайт репозитория

Существующий сайт NexusPC Project Hub находится в [`website/`](website/). Там сохранены документация, история, дорожная карта, поиск и фильтры архива, а также 50 ZIP-пакетов.

Для Cloudflare Pages Direct Upload используй отдельный пакет `NexusPC_Cloudflare_Pages_Existing_Site_Update_2026-12-01.zip`. Инструкция находится в [`website/docs/CLOUDFLARE_DIRECT_UPLOAD_RU.md`](website/docs/CLOUDFLARE_DIRECT_UPLOAD_RU.md).

## Границы безопасности

- До появления общего Relay используй отдельный Bot Token для каждого независимого polling-агента. Несколько процессов не должны одновременно опрашивать Telegram одним токеном.
- Разрешены только явно реализованные команды. Не открывай произвольное выполнение CMD, PowerShell или Bash.
- Критичные действия требуют явного подтверждения там, где это реализовано.
- Для Windows используется DPAPI; хранение токена Linux переносится в Secret Service.
- Сопряжение, ACL устройств, отзыв доступа, защита от повторов, rate limits и ротация ключей должны быть реализованы в production Relay. Наличие черновика Protocol Kit этого не гарантирует.

## Дорожная карта

Ближайшие этапы — валидация Windows 1.8.0, Linux 0.8.0, pre-Relay hardening и выбор транспорта Protocol Kit. Сначала планируются Linux Relay и multi-device, затем Windows Relay client. Android/iOS/macOS относятся к будущим этапам после готовности общего Relay/API. Это планы, а не уже выпущенные функции.

Актуальные отчёты о статусе, релизах, дорожной карте и проверке исходников лежат в [`website/docs/reports/`](website/docs/reports/).
