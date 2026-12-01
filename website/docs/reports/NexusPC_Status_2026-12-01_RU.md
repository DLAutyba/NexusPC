# Состояние NexusPC — 1 декабря 2026

## Windows / ZCode 1.7.0
**Статус:** Source pre-release. Support report исключает Bot Token, Telegram ID, installation ID, имя ПК, пути и содержимое логов. Ротация журнала проверяет 1 MiB перед каждой записью, предыдущий лог сохраняется как `app.2.log`; метаданные версии синхронизированы.

Source review: redacted report/metadata 12/12; extended regression 34/34; log rotation 5/5; monitoring/UI 18/18. Это static/source checks.

**Не проверено:** MSVC/MinGW native build, Inno Setup, clipboard UI, ротация при непрерывной записи, DPI/layout, tray lifecycle Windows 10/11 и live Telegram E2E.

SHA-256 source ZIP: `426a5ba6ced745b36a2d1815bc25b386782608be161fd6721ceefdc609e63607`.

## Linux 0.7.1 Beta
**Статус:** Beta source candidate, не stable binary release. Secret Service/libsecret хранит Bot Token. Миграция 0.7.0: write → read-back → exact compare → atomic plaintext token removal. При недоступном/заблокированном keyring старый config сохраняется; plaintext fallback отсутствует. `--doctor` проверяет D-Bus endpoint, права config, TLS/HTTPS и single-instance lock без вывода секретов.

Validation report: CTest 2/2, CLI smoke и 130 static/source checks.

**Не проверено:** production `libsecret` backend не компилировался из-за отсутствующих development files; Qt6 Widgets GUI не собирался; реальная D-Bus работа GNOME Keyring/KDE Wallet, desktop migration и Telegram Bot API E2E не проводились.

SHA-256 source ZIP: `89953d93d1a3ac4856478e16c953b426b74871bed308e5cf48f58c88ebf5ca88`.  
SHA-256 release package: `7b5f7db2d5141c69dca69d311429d3dcaf4811868633d804520a2a1728ef9a64`.

## Protocol Kit 0.2.1
**Статус:** Contract draft, не production Relay. 12 JSON schemas; 13 valid fixtures; 4 schema-invalid; 3 semantic-invalid; 4 unit tests. Message limit 64 KiB, complete command result limit 16 KiB. Транспорт не выбран; Ed25519 schema profile не является runtime подписью/верификацией. Нет Relay, Telegram adapter или подключённых клиентов. Server ACL, replay protection, atomic pairing consume, rate limit, key rotation и action-specific result schemas требуют runtime реализации и тестов. Protocol Kit 0.2.1 не интегрирован в Windows 1.7.0 или Linux 0.7.1.

## Публичный GitHub / сайт
Каталоги `platforms/` содержат старые bootstrap snapshots Windows 1.6.1 и Linux 0.5.0. Публичный архив сайта содержит 50 пакетов: 47 исторических и три актуальных архива Windows/Linux 1.7.0/0.7.1.

## Следующие этапы
Windows 1.8.0/1.9.0; Linux 0.8.0/0.9.0/1.0.0; Protocol Kit 0.3/0.4; Linux Relay 1.1.0–1.5.0; Windows 2.0.0; затем Android/iOS/macOS. См. [план релизов](RELEASE_PLAN_2026-12-01_RU.md) и [дорожную карту](../ROADMAP_RU.md).
