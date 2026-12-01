# План обновлений NexusPC

**Дата:** 1 декабря 2026. Текущая база: Windows 1.7.0 Source pre-release, Linux 0.7.1 Beta, Protocol Kit 0.2.1 draft. Версии — milestones, не обещанные даты.

| Ветка | Этап | Результат |
|---|---:|---|
| Windows | 1.8.0 | Regression, diagnostics, native build/runtime |
| Windows | 1.9.0 | Pre-Relay hardening and adapter boundary |
| Linux | 0.8.0 | Production libsecret + Qt6 + keyring runtime |
| Linux | 0.9.0 | Release candidate: installer/service/recovery/E2E |
| Linux | 1.0.0 | Stable single-node after acceptance gates |
| Protocol Kit | 0.3 | Transport ADR and session/auth specification |
| Protocol Kit | 0.4 | Local mock Relay and two-client integration tests |

## Windows 1.8.0 / 1.9.0
Закрыть регрессии DPAPI, pairing, polling, menu navigation, log rotation, redacted support report, tray lifecycle, autostart, DPI и power confirmations. Выполнить MSVC и MinGW Release builds, installer packaging, upgrade/uninstall, Windows 10/11 runtime и Telegram mock/E2E. Затем определить границу локального агента, capability layer и транспортного адаптера. Production Relay не включать.

## Linux 0.8.0
Основной риск 0.7.1: production libsecret path и Qt6 GUI не компилировались.
- Build с libsecret development files и обязательным `NEXUS_REQUIRE_LIBSECRET=ON`.
- Реальный D-Bus на GNOME Keyring и KDE Wallet, включая отсутствующий/заблокированный provider.
- Миграция 0.7.0: write → read-back → exact compare → atomic plaintext-field removal.
- При сбое старый config остаётся целым, plaintext fallback не создаётся.
- Qt6 build/runtime, worker thread, service handling, `--doctor`, logs и diagnostic redaction.

## Linux 0.9.0 / 1.0.0
Повторяемые install/update/uninstall/reinstall; systemd user service и XDG Autostart после logout/login/reboot; recovery network/D-Bus/keyring failures; Telegram Bot API E2E; CachyOS/KDE, Arch, Debian/Ubuntu; GUI/CLI runtime и screenshot/power actions с подтверждением. Linux 1.0.0 — stable только после полного acceptance checklist.

## Protocol Kit 0.3
Сравнить WebSocket и gRPC на одинаковом mock workflow: hello, heartbeat, read-only command/result, disconnect/reconnect. Сравнить dependency footprint, idle CPU/RAM, reconnect reliability, sleep/network-change, proxy/firewall behavior. ADR фиксирует транспорт, TLS/server identity, device auth handshake, framing, version negotiation, backoff+jitter, keepalive/timeouts, replay/duplicate protection и key rotation. Заменить общий JSON result на action-specific allowlisted schemas.

## Protocol Kit 0.4
Локальный mock Relay, два тестовых клиента, общие Windows/Linux fixtures, pairing challenge/proof, atomic code consumption, rate limiting, revoke, ACL, reconnect и негативные проверки. Это ещё не production deployment.

## Linux Relay 1.1.0–1.5.0
Один central Telegram polling ingress и исходящие authenticated TLS connections от агентов. User/account context и ACL формируются на сервере, payload агента не задаёт identity. Pairing — short-lived single-use code + device proof-of-possession, rate limit и revoke. Команды/результаты адресуются account/device; пользователи не видят чужие устройства. Добавить online/last-seen, device menu, key rotation, reconnect и multi-user E2E.

## Windows 2.0.0
Подключить Windows к тому же Relay protocol после Linux multi-device фазы. Сохранить DPAPI, local policy, pairing approval и power confirmation. Проверить Windows 10/11, installer upgrade/rollback и единый Telegram ingress для Windows/Linux.

## Android / iOS / macOS 1.0.0
После стабилизации Relay: Android/iOS status-control clients с учётом фоновых ограничений; отдельный macOS local agent на общем протоколе и нативной модели прав.

## Release gates
Stable не выдаётся по одному static audit. Каждый релиз имеет CHANGELOG, README, validation report и SHA-256; build, GUI/runtime и live E2E отражаются отдельно. Исторические ZIP не перезаписываются. Произвольный remote shell запрещён.
