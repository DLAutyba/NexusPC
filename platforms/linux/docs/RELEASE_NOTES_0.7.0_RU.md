# NexusPC Linux 0.7.0 Beta — диагностика и надёжность

## Изменения
- Добавлена CLI-команда `--doctor`: проверяет владельца и права конфигурации, наличие настроек Telegram, TLS/HTTPS-поддержку libcurl и single-instance lock.
- Диагностика не выводит Bot Token или Telegram ID, не выполняет запросы к Telegram API, не создаёт конфигурационные/служебные каталоги и не исправляет права автоматически.
- Добавлена явная обработка неожиданной нулевой записи в атомарном цикле сохранения конфигурации вместо потенциального бесконечного цикла.
- Версия GUI, CLI и диагностического отчёта берётся из единого `NEXUS_VERSION`, чтобы избежать устаревших строк в интерфейсе.

## Проверки
- Linux CLI Release build, CTest, smoke checks, GUI source audit, optimization audit, security audit, Telegram menu audit, recovery audit и doctor smoke test выполняются локальным `linux/scripts/build.sh`.
- В текущей сборочной среде Qt 6 Widgets отсутствует, поэтому GUI target не компилируется здесь; необходима дополнительная сборка и проверка на CachyOS/KDE.
- Live Telegram E2E не выполнялся.
