# NexusPC / ZCode — полный реестр истории и архивов

**Срез файловой библиотеки:** 30 ноября 2026 г.  
**Назначение:** единая запись происхождения веток, релизных ZIP, проверок и известных ограничений. Этот документ составлен по фактическим архивам, README/CHANGELOG и сохранённым отчётам, а не только по пересказу переписки.

## Итог инвентаризации

- Найдено и сохранено **68 ZIP-записей Library**: 67 архивов NexusPC/NexusAPP и один архив `logs.zip`, который не имеет NexusPC-названия и поэтому отдельно помечен как не классифицированный.
- Все **68 архивов прошли ZIP CRC test** после копирования в рабочее хранилище.
- Для 67 NexusPC/NexusAPP архивов это **48 уникальных содержимых**. С добавлением отдельного `logs.zip` в общей подборке 68 архивов получается 49 уникальных SHA-256. Повторные загрузки не являются новыми версиями.
- Размер NexusPC/NexusAPP ZIP вместе: около **12.1 MB**; плюс отдельный `logs.zip` (62,020 байт).
- Три файла Windows 1.6.1 и три файла Linux 0.4.2 Hotfix1 проверялись отдельно; дубликаты совпадают по SHA-256. В полном пакете имена исходных копий сохранены.
- В проектной папке Library также лежат отчёты, дорожные карты и HTML-карты. Основные документы включены в комплект; сам реестр и CSV/суммы вынесены рядом с ZIP.

## Как читать историю

Нумерация не является одной простой прямой линией. Существовали самостоятельные Claude и ZCode реализации, затем отдельная Linux-ветка. Не следует автоматически считать, что одноимённые номера означают одинаковую базу кода.

### 1. Самый ранний Windows-проект

**`NexusPC_Project.zip`** (первый найденный архив; версия в имени не указана). Это исходный Windows C++20/Win32 проект: WinHTTP для Telegram Bot API, DPAPI для токена, GDI+ UI, tray, конфигурация/автозапуск, системная информация, процессы/скриншот, Wake-on-LAN, CMake и Inno Setup. README прямо говорит, что Windows-сборка и запуск не были проверены в среде подготовки. Две дополнительные Library-копии `NexusPC_Project(1).zip` и `(2).zip` имеют тот же SHA-256, что и оригинал.

**`NexusAPP.zip`** — отдельный ранний bundle (111 файлов, около 2.63 MB), внутри которого обнаружены не только исходники, но и собранный Windows EXE, `mocktg.exe`, тестовые файлы, build/cache артефакты и UI smoke screenshots. Это важный исторический пакет, но не следует считать его современной чистой поставкой или использовать его EXE как доказательство сборки более поздних версий.

**`NexusPC_Project_v1.1_source.zip`** — обновлённый чистый исходный пакет Windows. Базовые технологии те же: C++20, Win32, WinHTTP, DPAPI, GDI+. README по-прежнему указывает, что нативная сборка и запуск на Windows требуют проверки.

### 2. Параллельные Windows-ветки: Claude и ZCode

В конце 28 ноября появились:
- `NexusPC_Claude_GUI_updated.zip` — ветка Claude с переработанным тёмным Dashboard, owner-draw навигацией, карточками и GDI-иконками. Backend, Telegram, DPAPI, авторизация, системные команды и WoL в том отчёте не переписывались.
- `NexusPC_ZCode_fixed_sources.zip` — исправленная ZCode ветка. Основной фокус: lifecycle окна/трея, безопасное управление потоками, Telegram pairing, HTTPS/API ограничения, nonce-подтверждения и улучшение E2E mock test harness.

Следом появились самостоятельные `NexusPC_Claude_v1.2_reviewed.zip` и `NexusPC_ZCode_v1.2_reviewed.zip`, GitHub-экспорты и audited-пакеты. Отчёт v1.2 отдельно подтверждает, что ветки **не слиты**. Ветка ZCode получила `NexusPC_ZCode_Audited_1.2.1.zip`; Claude — `NexusPC_Claude_Audited_1.1.1.zip`.

### 3. Серия MultiBuild: Claude 1.1.x и ZCode 1.2.x

Загруженные ZIP-версии по имени:

- Claude: `1.1.1`, `1.1.2`, `1.1.3`, `1.1.4`, `1.1.5`, `1.1.6`, `1.1.6_Hotfix1`, `1.1.7_Fixed`, `1.1.8_UIFix`.
- ZCode: `1.2.2`, `1.2.3`, `1.2.4`, `1.2.5`, `1.2.5_Hotfix1`, `1.2.6_Fixed`, `1.2.7_AuditFix`, `1.2.8_DashboardRefresh`.

Аудит `NexusPC_Audit_Full.md` зафиксировал реальные дефекты, а не косметические придирки: уязвимые места Win32 lifecycle/renderer cleanup, некорректная пауза polling, сохранение старых подтверждений после Stop/Restart, риск ошибочной CPU-метрики при неудачном sample/PID reuse, а также MinGW resource compiler/path-with-spaces проблему. Отчёты последующих исправлений описывают закрытие части найденных проблем и усиление test harness. Это всё ещё статические проверки, а не доказательство корректной работы Windows runtime.

### 4. Dashboard redesign и ZCode 1.3.0 / 1.4.0

- `NexusPC_Claude_1.2.0_ImbaUI.zip`: Claude-вариант с вертикальной боковой навигацией и более оформленным control-center Dashboard.
- `NexusPC_ZCode_1.2.9_ImbaDashboard.zip`: ZCode-вариант с доработанным Direct2D dashboard, карточками статуса/ресурсов и согласованной палитрой.
- `NexusPC_ZCode_1.3.0_Themes_Settings_Animations.zip`: три темы (сине-графитовая, чёрная, светлая), отдельная страница Settings, короткие fade-переходы и плавные полосы CPU/RAM/Disk, уточнения Wake-on-LAN UI. Архив содержит чистые исходники, не EXE.
- `NexusPC_ZCode_1.4.0_Device_Diagnostics_Alerts.zip`: база ZCode 1.3.0, постоянный Installation ID `NXC-...`, `/device`, `/disks`, `/alerts`; CPU/RAM alert по порогу 90% в течение 60 секунд и нормализация ниже 85%. Relay в версии отсутствует.

### 5. Windows 1.5.x и 1.6.x

**Важно о происхождении:** сохранённый аудит говорит, что Windows 1.5.0 основана на 1.3.0 и выборочно перенесла функции из development snapshot 1.4.0. Это не буквальная последовательная сборка всех изменений 1.4.0 поверх исходников 1.5.0.

- `NexusPC_Windows_1.5.0_Source.zip`: установка и/или конфигурация lifecycle notifications, сохранение выбранных функций Device ID/diagnostics/alerts. Это source package.
- `NexusPC_Windows_1.5.5_Source.zip`: небольшой патч к 1.5.0. About page получила «Открыть папку журналов» и «Копировать Installation ID»; обновлён User-Agent. Pairing, Telegram transport, DPAPI и системные действия не переписывались. В Library загружено четыре побайтно одинаковых ZIP-копии этой версии.
- `NexusPC_Windows_1.6.0_Source.zip` и `NexusPC_Windows_1.6.0_Source_RECHECK1.zip`: Online lifecycle notification после запуска агента/входа пользователя, повтор доставки при сетевых ошибках с интервалом не чаще 30 секунд, кнопка проверки Telegram и улучшения release packaging. Это не аппаратное определение включения питания: user-level автозапуск стартует после входа пользователя в Windows.
- `NexusPC_Windows_1.6.1_Source.zip`: компактное Telegram home menu: Status, Diagnostics, Management, Notifications, Help; вложенные страницы, возврат назад и редактирование того же сообщения вместо длинного списка/спама. Текстовые команды сохранены, выключение/перезагрузка по-прежнему требуют подтверждения. Статический release/menu audit: 30/30 PASS. Windows EXE, Inno Setup installer и live Telegram E2E в этой среде не собирались и не запускались.

**Текущий Windows архив:** `NexusPC_Windows_1.6.1_Source.zip` — 204,423 байта, 87 ZIP entries, SHA-256:
`27b2e467c6e9de05d363e95717cfbb1a3266ab504ca46a9b9e16f513dffba5be`

В Library лежат три экземпляра 1.6.1. Все три SHA-256 совпадают, то есть это побайтно одинаковые копии одного архива.

### 6. Отдельная Linux-ветка

Linux — отдельная реализация, не простая сборка Windows-кода под другую ОС. Её первая цель — перенести согласованную логику ZCode, но сохранить Linux-native CLI/Qt/systemd архитектуру.

- `NexusPC_ZCode_Linux_Alpha_0.1.0_Source.zip`: первая исходная Alpha-поставка Linux.
- `NexusPC_Linux_0.1.0_Alpha_x86_64_Debian13.zip`: отдельный бинарный пакет для x86-64 Debian 13; не путать с исходным ZIP 0.1.0.
- `NexusPC_Linux_0.2.0_Alpha_Source.zip`: добавлен Qt6 Widgets GUI с Dashboard, CPU/RAM, сведения об ОС/диске/аптайме, управление агентом, настройки Telegram, список процессов. CLI собран GCC 14.2, CTest 1/1, smoke/security static audit 13/13. GUI не собран в исходной среде из-за отсутствия Qt6 development пакета. Bot Token хранится plaintext в JSON с правами `0600`/каталогом `0700`, не шифруется.
- `NexusPC_Linux_0.3.0_Beta_Source.zip`: `/network`, CPU/RAM alerts и lifecycle notifications; остаётся Beta source.
- `NexusPC_Linux_0.3.1_Beta_Source.zip`: настройки темы, частоты обновления (1.2/2/5 s) и анимаций для GUI; корректное завершение агента через SIGTERM с ожиданием и отдельным подтверждением принудительного завершения. CLI реально собран и проверен; GUI Qt6 не компилировался/не запускался.
- `NexusPC_Linux_0.4.0_Beta_Source.zip` + `RECHECK1`: GUI/systemd lifecycle изменён так, чтобы GUI управлял одним user service, а не плодил второй polling-процесс; добавлены диагностическая сводка, source installer, backoff для временных сетевых ошибок. CLI собран GCC 14.2 и Clang 17; Qt6 GUI всё ещё не собран.
- `NexusPC_Linux_0.4.2_Beta_Source.zip`: компактное Telegram home menu из пяти разделов, вложенные страницы и возврат назад. `Hotfix1` чинит отсутствовавшие объявления systemd state-полей, ломавшие компиляцию GUI исходников.
- `NexusPC_Linux_0.5.0_Beta_Source.zip`: отдельные переключатели автозапуска агента через `systemd --user` и GUI через XDG desktop autostart; просмотр последних 60 строк журнала агента; улучшенная диагностика HTTP 409 и объяснение конфликта одновременного polling одним Bot Token.

**Текущий Linux архив:** `NexusPC_Linux_0.5.0_Beta_Source.zip` — 92,411 байт, 58 ZIP entries, SHA-256:
`e59500b8c48ea74b6358195ff7eafe47cd09f3ebe71d40f91fbc7bd2d4331db4`

Linux 0.5.0 проверки: CLI clean build GCC 14.2 PASS, CTest 1/1, smoke PASS, security audit 18/18, Telegram menu audit 11/11, GUI/systemd/autostart source audit 23/23, recovery diagnostics 7/7. Но Qt6 GUI не компилировался, Telegram Bot API E2E и физический reboot/login test на CachyOS/KDE не выполнялись. Автозапуск user service начинается после входа пользователя в систему, а не до входа. Токен хранится в `config.json` с ограниченными правами, но не зашифрован.

### 7. Claude GUI redesign 1.2.0 как отдельный эксперимент

`NexusPC_Claude_MultiBuild_1_2_0_GUIRedesign.zip` — отдельная Claude-ветка, не слитая с текущим ZCode. В ней переработан Win32 GUI, но исторически она была рассмотрена как экспериментальный параллельный прототип. Не считать её автоматической заменой Windows 1.6.1.

## Связи веток и важные архитектурные ограничения

- Claude и ZCode некоторое время развивались параллельно, с отдельными исходниками и UI-стеками.
- Linux отделён от Win32-реализации: CLI agent + optional Qt6 GUI + user systemd.
- Пока нет Relay, **нельзя запускать несколько независимых polling-агентов с одним Bot Token**. Это даёт HTTP 409. Использовать отдельный bot token на каждый компьютер.
- Linux 0.5.0 пока не имеет постоянного `deviceId`; Windows 1.6.1 уже имеет постоянный `NXC-...` Installation ID. Сам ID не является ключом аутентификации.
- Не добавлять произвольный shell/PowerShell/CMD. Telegram Bot API используется как транспорт команд; личные Telegram-сессии, cookies, MTProto и Telegram Desktop `tdata` не нужны и не используются.

## Планы, а не реализованные функции

Сохранённая дорожная карта предлагает:
- Linux 0.6.0: постоянный случайный Installation ID и polishing Settings.
- Linux 0.7.x: Secret Service / KWallet, чтобы не хранить bot token открытым в config.
- Linux 0.8.x: стабилизация и настоящие CachyOS/KDE тесты.
- Linux 1.0.0: только после функционального паритета и release stabilization.
- Linux 1.5.0: первая фаза Relay/multi-device для Linux узлов.
- Windows 2.0.0: подключение Windows-агента к тому же Relay.

Это документированный план, а не утверждение, что эти функции уже есть в коде.

## Полный перечень ZIP

Полный пофайловый перечень из Library (включая отдельно классифицированный `logs.zip`) с размером, числом entries, CRC и SHA-256 находится рядом в `NexusPC_Archive_Inventory.csv`; `NexusPC_Archive_SHA256SUMS.txt` содержит суммы всех архивов. В комплекте `NexusPC_Project_History_Full_Archive.zip` каждый ZIP сохранён отдельным файлом под исходным именем: NexusPC/NexusAPP лежат в `archives/`, неизвестный по отношению к проекту `logs.zip` — в `unclassified/`, ключевые отчёты — в `reports/`.

### Ограничение охвата истории

Самый ранний найденный в доступной Library архив проекта — `NexusPC_Project.zip` от 28 ноября 2026 г. Я не нашёл отдельный Windows ZIP с номером версии до него, поэтому не присваиваю первому snapshot выдуманный номер вроде 1.0.0. История переписки до ранних загруженных артефактов может содержать решения, которые не попали в архивы/сохранённые документы; они здесь не выдумываются.
