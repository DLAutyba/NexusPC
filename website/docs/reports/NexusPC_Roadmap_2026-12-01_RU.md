# NexusPC — дорожная карта версий

**Состояние: 1 декабря 2026.** Номера обозначают целевые этапы, не обещанные даты. Версии Windows и Linux нумеруются независимо.

## Текущее состояние
| Ветка | Версия | Статус |
|---|---:|---|
| Windows / ZCode | 1.7.0 | Source pre-release; нативная сборка/runtime требуют проверки на Windows |
| Linux | 0.7.1 | Beta source; Secret Service есть в исходниках, production libsecret и D-Bus runtime не подтверждены |
| Protocol Kit | 0.2.1 | Контрактный draft; транспорт не выбран, Relay отсутствует |
| Android / iOS / macOS | — | Не реализованы |

## Windows 1.x
### 1.8.0 — Regression and diagnostics
- Закрыть дефекты диагностики, логирования, lifecycle и сетевого восстановления.
- Регрессии: pairing, DPAPI, Telegram polling/menu, power confirmation, tray, autostart, DPI и safe support report.
- Проверить Windows 10/11 x64 на чистой системе.
- Выполнить MSVC и MinGW Release builds, Inno Setup, upgrade/uninstall.
- Не подключать production Relay.

### 1.9.0 — Pre-Relay hardening
- Зафиксировать границу local agent / capabilities / transport adapter.
- Проверить Device ID, восстановление после потери сети и отказ на неизвестных командах.
- Подготовить интерфейс адаптера без включения Relay.
- Закрыть Windows 10/11 regression matrix.

## Linux 0.x → 1.0.0
### 0.8.0 — Secret Service integration verification
- Собрать production backend с libsecret development files и обязательным `NEXUS_REQUIRE_LIBSECRET=ON`.
- D-Bus runtime на GNOME Keyring и KDE Wallet, включая locked/missing provider.
- Проверить миграцию 0.7.0: write → read-back → exact compare → атомарное удаление plaintext token.
- При отказе keyring старый config остаётся целым; plaintext fallback отсутствует.
- Собрать Qt6 GUI; проверить worker thread, закрытие окна и запуск службы.
- Проверить `--doctor`, логи и отсутствие секретов.

### 0.9.0 — Release candidate
- Установка, обновление, удаление и повторная установка.
- systemd user service и XDG Autostart после logout/login и reboot.
- Recovery при сетевых ошибках, остановке D-Bus, locked keyring и crash агента.
- Telegram Bot API E2E с отдельным тестовым ботом.
- CachyOS/KDE Plasma, Arch Linux, Debian/Ubuntu.
- GUI/CLI runtime; screenshot/power actions с явным подтверждением.

### 1.0.0 — Stable single-node
Только после production libsecret build, реальной keyring migration, Qt6 GUI build/runtime, installer lifecycle, systemd/XDG, Telegram E2E, security review и воспроизводимого release package. Статического аудита недостаточно для stable.

## Protocol Kit
### 0.3 — Transport decision
- Один mock workflow для WebSocket и gRPC: hello, heartbeat, read-only command/result, disconnect/reconnect.
- Сравнить dependency footprint, idle CPU/RAM, reconnect success, поведение после сна/смены сети и firewall/proxy.
- Принять ADR; до этого WebSocket и gRPC остаются кандидатами.
- Описать TLS/server identity, device authentication, framing, version negotiation, backoff+jitter, keepalive, timeouts и лимиты.
- Добавить replay protection, duplicate-delivery handling и план key rotation.
- Заменить общий `command.result.data` на action-specific allowlisted schemas.

### 0.4 — Mock Relay
- Локальный mock Relay без публичного production deployment.
- Два тестовых клиента, общие fixtures для Windows/Linux.
- Pairing challenge/proof, одноразовое потребление кода, rate limiting, revoke и reconnect.
- Server ACL из authenticated session, не из payload агента.
- Негативные проверки на подмену аккаунта/устройства, истёкшие и повторные сообщения.
- Без shell/exec/PowerShell/Bash.

## Multi-device Relay
### Linux 1.1.0–1.2.0 — foundation
- Один центральный Telegram Bot API polling ingress.
- User accounts, device registry, device identity и server-side ACL context.
- Исходящие аутентифицированные TLS-соединения от агентов.
- Одноразовый короткоживущий pairing code + proof-of-possession, rate limiting и revoke.
- Команды и результаты адресуются account/device.
- Online/Offline, Last Seen и изоляция устройств разных пользователей.
- Reconnect, heartbeat, key rotation и восстановление сессии.

### Linux 1.3.0–1.5.0 — hardening
- Меню устройств в Telegram и независимые настройки узлов.
- ACL-проверка каждого запроса, команды и результата.
- Re-auth для чувствительных действий, аудит безопасности, graceful upgrade.
- E2E нескольких пользователей и устройств.
- Linux 1.5.0 — первая полноценная Relay/multi-device фаза.

### Windows 2.0.0 — Relay client
- Подключить Windows к зафиксированному контракту и транспорту.
- Сохранить DPAPI, local policy, pairing approvals и power confirmations.
- Device identity, pairing/revoke и адресация команд.
- Windows 10/11, MSVC/MinGW, installer upgrade/rollback.
- Проверить Windows и Linux узлы через один Telegram ingress без конфликта polling.

## Android / iOS / macOS
После стабилизации Relay:
- Android 1.0.0 — мобильный status/control client с учётом background limits.
- iOS 1.0.0 — мобильный клиент с учётом ограничений фоновых соединений/уведомлений.
- macOS 1.0.0 — отдельный local agent на общем протоколе с нативной моделью прав.

## Общие правила выпуска
1. Windows и Linux имеют независимые версии и changelog.
2. Каждый релиз содержит source, release notes, validation report и SHA-256.
3. Исторические ZIP не перезаписываются.
4. Static audit, build, GUI/runtime и live E2E фиксируются отдельно.
5. Stable разрешён только после полного acceptance checklist.
6. Все действия allowlisted; произвольный удалённый shell не является целью.
