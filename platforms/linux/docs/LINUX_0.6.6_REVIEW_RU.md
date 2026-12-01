# NexusPC Linux 0.6.6 — hotfix review

## Исправления
- `ReadProcessRssBytes(pid)` считывает резидентную память заданного PID и отклоняет PID <= 0.
- GUI показывает GUI RSS, RSS агента и их сумму; для systemd берётся `MainPID`, для дочернего агента — `QProcess::processId()`.
- История RAM хранит измерения каждые 5 секунд и вычисляет min / average / max за скользящие 60 секунд. Данные не записываются на диск.
- Первичная пассивная проверка `systemctl show` теперь асинхронная; синхронные проверки оставлены только для явных действий управления службой.

## Проверки
- Release CLI build: passed.
- CTest: 2/2 passed.
- GUI source audit: 13/13 passed.
- Optimization audit: 24/24 passed.
- Security static audit: 18/18 passed.
- Recovery diagnostics audit: 7/7 passed.
- Telegram menu audit: 11/11 passed.
- Qt6 Widgets отсутствует в среде, поэтому Linux GUI не компилировался и визуально не проверялся.

## Ограничения
Сумма RSS GUI и агента может повторно учитывать общие страницы библиотек. Она является суммой показателей процессов, а не точным PSS/cgroup accounting.
