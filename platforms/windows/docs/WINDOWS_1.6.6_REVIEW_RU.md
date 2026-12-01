# NexusPC Windows 1.6.6 — hotfix review

## Исправления
- Добавлен `ScrollViewport`: страница настроек клиппируется по окну, содержимое перемещается колесом мыши, hit-testing учитывает смещение.
- Renderer получил Push/Pop clip и transform helpers.
- Working Set измеряется каждые пять секунд; интерфейс показывает фактические min / average / max за скользящую минуту вместо условных ±10%.

## Проверки
- Optimization source audit: 18/18 passed.
- Release metadata audit: 34/34 passed.
- Нативная компиляция MSVC/MinGW отсутствует в текущей среде; GUI runtime на Windows 10/11 не проверен.
