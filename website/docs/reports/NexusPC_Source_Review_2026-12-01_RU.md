# NexusPC — обзор актуальных исходников

**Дата проверки:** 1 декабря 2026 г.  
**Полученные версии:** Windows 1.7.0 Source; Linux 0.7.1 Beta Source + Release Package.

## Целостность архивов

| Архив | SHA-256 |
|---|---|
| `NexusPC_Windows_1.7.0_Source.zip` | `426a5ba6ced745b36a2d1815bc25b386782608be161fd6721ceefdc609e63607` |
| `NexusPC_Linux_0.7.1_Source.zip` | `89953d93d1a3ac4856478e16c953b426b74871bed308e5cf48f58c88ebf5ca88` |
| `NexusPC_Linux_0.7.1_Release_Package.zip` | `7b5f7db2d5141c69dca69d311429d3dcaf4811868633d804520a2a1728ef9a64` |

Вложенный `NexusPC_Linux_0.7.1_Source.zip` внутри Release Package имеет тот же SHA-256, что и отдельный загруженный Linux Source ZIP. Версии CMake, Windows resources и installer metadata согласованы с именами релизов.

## Linux 0.7.1 Beta

### Что подтверждено

- В исходниках есть реальная реализация `libsecret` / freedesktop Secret Service (`org.freedesktop.secrets`).
- Перед удалением старого plaintext-токена из `config.json` выполняются запись в keyring и контрольное чтение с точным сравнением.
- При ошибке keyring старый config не должен автоматически очищаться; plaintext fallback отсутствует.
- `--doctor` проверяет Secret Service endpoint, не читает содержимое keyring и не запускает миграцию.
- Конфигурация сохраняет ограниченные права доступа; локальные CLI-команды работают независимо от keyring.

### Выполненные проверки в текущей среде

- CLI CMake Release build без libsecret: PASS.
- CTest: 2/2 PASS.
- `tests-smoke.sh`: PASS.
- `doctor_smoke.py`: PASS.
- Secret storage audit: 14/14.
- Doctor audit: 13/13.
- Static security audit: 18/18.
- GUI source audit: 13/13; systemd/dashboard audits: 23/23 и 7/7.
- Telegram menu audit: 11/11.
- Optimization audit: 24/24.
- Recovery diagnostics audit: 7/7.

### Ограничения

В текущей среде отсутствуют `libsecret-1` development files и Qt6 Widgets development package. Поэтому production-ветка Secret Service не компилировалась, GUI target не собирался, реальный GNOME Keyring/KWallet и D-Bus migration runtime не проверялись. Это остаётся Beta source candidate, а не полностью подтверждённый бинарный релиз.

## Windows 1.7.0

### Выполненные статические проверки

- Release audit: 12/12.
- Extended release/regression audit: 34/34.
- Log rotation audit: 5/5.
- Optimization regression audit: 18/18.

### Ограничения

Нативная сборка MSVC/MinGW, Inno Setup installer и GUI/runtime Windows 10/11 в текущей среде не выполнялись. Эти результаты подтверждают статические source contracts, не runtime.

## Состояние общей архитектуры

Загруженные приложения остаются одноузловыми агентами. Общий Relay, общий Telegram Bot Adapter, device-auth handshake и многопользовательский ACL runtime в них ещё не интегрированы. Не следует считать существующие `/pair` или Telegram polling уже совместимыми с новым Relay-протоколом.

Отдельный Protocol Kit 0.2 был проверен и в его тестовом валидаторе найден дефект: standalone capability fixture ошибочно обрабатывался как сообщение с `message_type`. Исправление подготовлено отдельно как Protocol Kit 0.2.1. Его тесты проходят:

- JSON Schema: 12 схем;
- valid fixtures: 13/13;
- schema-invalid fixtures: 4/4 отклонены;
- semantic-invalid fixtures: 3/3 отклонены;
- unit tests: 4/4 PASS.

## Предлагаемый следующий шаг

Не подключать Relay прямо к текущим приложениям. Сначала подготовить Protocol Kit 0.3: сравнить WebSocket и gRPC на одинаковом mock workflow, выбрать транспорт отдельным ADR, определить TLS identity, device authentication handshake, reconnect/backoff, framing и replay handling. До реализации сетевого runtime нужно также заменить общий `command.result.data` на action-specific allowlisted schemas.

Windows 1.7.0 и Linux 0.7.1 следует оставить неизменёнными исходными baseline-версиями. Все дальнейшие архитектурные изменения вести отдельными копиями/ветками с сохранением этих архивов.
