# NexusPC Linux 0.2.0 Alpha — отчёт сборки и проверок

Дата: 29.11.2026

## Изменения

- Добавлен Qt 6 Widgets GUI: тёмная панель обзора, CPU/RAM, сведения об ОС/диске/аптайме, управление запуском агента, настройки Bot Token и Telegram ID, таблица процессов, страница о программе.
- Добавлены desktop entry и scalable SVG icon.
- GUI запускает отдельный `nexus-pc-control` через `QProcess`; токен не передаётся в аргументах процесса и не выводится в интерфейс после сохранения.
- Добавлен CI workflow, который устанавливает Qt 6 и обязан собрать GUI target.
- Для Bot API запросов отключены proxy-переменные окружения libcurl; TLS проверки сохранены, redirects выключены.
- Добавлен статический аудит секретов и Telegram session-related surface.

## Проверки, выполненные в текущем контейнере

- Release build CLI-агента GCC 14.2: PASS.
- CTest: 1/1 PASS.
- CLI/filesystem smoke test: PASS (создание конфига, права 0600/0700, отсутствие токена в выводе, системные метрики и список процессов).
- Security static audit: 13/13 PASS.
- YAML parsing GitHub Actions workflow: PASS.
- Проверка исходного дерева на файлы `.session`, `.token`, `.key`: PASS.
- ZIP CRC: должен быть проверен после упаковки.

## Что не удалось проверить

- В контейнере нет Qt 6 development package. Поэтому `nexus-pc-control-gui` не был скомпилирован здесь, и GUI не запускался/не скриншотился. Для этого добавлен обязательный Qt-enabled GitHub Actions build step, но сам workflow ещё не запускался в репозитории пользователя.
- Нет реального Telegram Bot API E2E: не использовался пользовательский токен и не отправлялись реальные команды.
- Нет penetration test или runtime проверки на Ubuntu/Fedora/Arch.

## Замечания по безопасности

- В Linux 0.2.0 нет Telegram Desktop session, MTProto, tdata или cookies. Используется только Bot API token.
- Bot Token пока хранится открытым текстом в `~/.config/nexus-pc-control/config.json`, с правами `0600`; это ограничение явно показано в GUI. Следующий security этап — интеграция с Secret Service (GNOME Keyring/KWallet) с безопасным fallback.
- Статические проверки не гарантируют отсутствие неизвестных уязвимостей.
