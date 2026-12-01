(() => {
  'use strict';
  const data = window.NEXUSPC_DATA || {};
  const $ = (s, root = document) => root.querySelector(s);
  const $$ = (s, root = document) => [...root.querySelectorAll(s)];
  let preferredLanguage = 'ru';
  try { preferredLanguage = localStorage.getItem('NEXUSPC_LANG') === 'en' ? 'en' : 'ru'; } catch {}
  const state = { tab: 'docs', filter: 'all', search: '', guide: 'windows', lang: preferredLanguage };
  const I18N = {
    'Документация':['Документация','Documentation'],
    'История и roadmap':['История и план развития','History & roadmap'],
    'Архивы и релизы':['Архивы и релизы','Archives & releases'],
    'PROJECT WORKSPACE':['РАБОЧЕЕ ПРОСТРАНСТВО','PROJECT WORKSPACE'],
    'LATEST SOURCE BUILDS':['ПОСЛЕДНИЕ ИСХОДНЫЕ СБОРКИ','LATEST SOURCE BUILDS'],
    'ZCode · source pre-release':['ZCode · предварительная версия исходников','ZCode · source pre-release'],
    'CLI + Qt6 source':['CLI + исходники Qt6','CLI + Qt6 source'],
    'PROJECT SNAPSHOT':['СОСТОЯНИЕ ПРОЕКТА','PROJECT SNAPSHOT'],
    'История восстановлена по найденным ZIP, CHANGELOG и отчётам проверки.':['История восстановлена по найденным ZIP, CHANGELOG и отчётам проверки.','History reconstructed from available ZIP archives, changelogs and validation reports.'],
    'PUBLIC REPOSITORY / PUBLIC DOCS':['ПУБЛИЧНЫЙ РЕПОЗИТОРИЙ / ДОКУМЕНТАЦИЯ','PUBLIC REPOSITORY / PUBLIC DOCS'],
    'DOCUMENTATION':['ДОКУМЕНТАЦИЯ','DOCUMENTATION'],
    'HISTORY / ROADMAP':['ИСТОРИЯ / ПЛАН РАЗВИТИЯ','HISTORY / ROADMAP'],
    'ARCHIVE / RELEASES':['АРХИВЫ / РЕЛИЗЫ','ARCHIVES / RELEASES'],
    'ARCHIVE VERIFIED · 01 DEC 2026':['АРХИВ ПРОВЕРЕН · 30 НОЯБРЯ 2026','ARCHIVE VERIFIED · 01 DEC 2026'],
    'GitHub Repository':['Репозиторий GitHub','GitHub repository'],
    'CROSS-PLATFORM PC CONTROL / PROJECT DOCUMENTATION':['КРОССПЛАТФОРМЕННОЕ УПРАВЛЕНИЕ ПК / ДОКУМЕНТАЦИЯ','CROSS-PLATFORM PC CONTROL / PROJECT DOCUMENTATION'],
    'One control layer.':['Единый центр управления.','One control layer.'],
    'Every machine.':['Для каждого компьютера.','Every machine.'],
    'NexusPC — проект локального управления и мониторинга компьютера через Telegram Bot API. Две независимые реализации: Windows на базе ZCode и Linux на базе C++ / systemd с опциональным Qt6 GUI.':['NexusPC — проект локального управления и мониторинга компьютера через Telegram Bot API. Он включает две независимые реализации: Windows на базе ZCode и Linux на C++ / systemd с опциональным Qt6 GUI.','NexusPC is a local PC monitoring and control project built around the Telegram Bot API. It has two independent implementations: Windows using ZCode and Linux using C++ / systemd with an optional Qt6 GUI.'],
    'Открыть архив релизов':['Открыть архив релизов','Browse releases'],
    'История проекта':['История проекта','Project history'],
    'уникальных опубликованных ZIP':['уникальных опубликованных ZIP','unique published ZIP archives'],
    'Beta · current snapshot':['Бета · текущий снимок исходников','Beta · current source snapshot'],
    'Windows + Linux':['Windows + Linux','Windows + Linux'],
    '01 / PRODUCT OVERVIEW':['01 / ОБЗОР ПРОЕКТА','01 / PRODUCT OVERVIEW'],
    'Что такое NexusPC':['Что такое NexusPC','What is NexusPC'],
    'Не удалённый терминал и не универсальный shell. Это ограниченный набор управляемых функций, привязанных к авторизованному Telegram-пользователю.':['Это не удалённый терминал и не универсальная оболочка. NexusPC предоставляет ограниченный набор функций, доступных только сопряжённому Telegram-пользователю.','NexusPC is not a remote terminal or a general-purpose shell. It provides a limited set of controls tied to an authorized Telegram account.'],
    'Состояние системы':['Состояние системы','System status'],
    'Сводка CPU, RAM, дисков, аптайма и состояния агента. Набор доступных метрик зависит от ОС и версии.':['Сводка CPU, RAM, дисков, времени работы и состояния агента. Доступные метрики зависят от ОС и версии.','A summary of CPU, memory, disks, uptime and agent status. Available metrics depend on the operating system and version.'],
    'Управление через Bot API':['Управление через Bot API','Bot API control'],
    'Команды и inline-меню в личном чате с сопряжённым пользователем. Токен бота, не личная Telegram-сессия.':['Команды и inline-меню доступны в личном чате с сопряжённым пользователем. Используется токен бота, а не личная Telegram-сессия.','Commands and inline menus are available in a private chat with the paired user. NexusPC uses a bot token, not a personal Telegram session.'],
    'Диагностика и уведомления':['Диагностика и уведомления','Diagnostics and alerts'],
    'Статус соединения, безопасные диагностические сведения и оповещения о выбранных системных событиях.':['Состояние соединения, диагностические сведения и уведомления о выбранных системных событиях.','Connection status, diagnostic information and alerts for selected system events.'],
    'Ограниченные действия':['Ограниченные действия','Restricted actions'],
    'Опасные системные действия требуют отдельного подтверждения. Произвольное выполнение команд не является частью проекта.':['Системные действия с последствиями требуют отдельного подтверждения. Произвольное выполнение команд не входит в проект.','Sensitive system actions require explicit confirmation. Arbitrary command execution is not part of the project.'],
    '03 / QUICK START':['02 / БЫСТРЫЙ СТАРТ','02 / QUICK START'],
    'Инструкции по платформам':['Инструкции для платформ','Platform guides'],
    'Архивы содержат исходный код. Для запуска нужно собрать приложение на целевой ОС и настроить тестового Telegram-бота.':['Архивы содержат исходный код, а не готовые исполняемые файлы. Приложение нужно собрать на целевой ОС и настроить отдельного тестового Telegram-бота.','Archives contain source code, not ready-to-run binaries. Build the application on the target OS and configure a separate test Telegram bot.'],
    'Сборка и первый запуск':['Сборка и первый запуск','Build and first launch'],
    'Исходный проект C++20 / Win32. Пакет не содержит готового EXE.':['Исходный проект C++20 / Win32. В пакете нет готового EXE.','C++20 / Win32 source project. No prebuilt EXE is included.'],
    'Скачай исходный ZIP':['Скачайте ZIP с исходниками','Download the source ZIP'],
    'Используй `NexusPC_Windows_1.6.1_Source.zip` из вкладки архивов. Распакуй в отдельную папку, путь желательно без спецсимволов.':['Скачайте `NexusPC_Windows_1.6.1_Source.zip` во вкладке архивов. Распакуйте его в отдельную папку; лучше использовать путь без специальных символов.','Download `NexusPC_Windows_1.6.1_Source.zip` from the Archives tab. Extract it to a separate folder, preferably using a path without special characters.'],
    'Подготовь Windows toolchain':['Подготовьте инструменты Windows','Prepare the Windows toolchain'],
    'Нужны CMake, C++ toolchain и Windows SDK. В проекте есть `build.bat` и инструкция `BUILD_WINDOWS_RU.md`.':['Понадобятся CMake, компилятор C++ и Windows SDK. В проекте есть `build.bat` и инструкция `BUILD_WINDOWS_RU.md`.','You need CMake, a C++ toolchain and the Windows SDK. The project includes `build.bat` and `BUILD_WINDOWS_RU.md`.'],
    'Собери Release':['Соберите Release','Build Release'],
    'Открой терминал в корне проекта и запусти команду ниже. Не запускай параллельно другой polling-агент с тем же Bot Token.':['Откройте терминал в корне проекта и выполните команду ниже. Не запускайте параллельно другой polling-агент с тем же токеном бота.','Open a terminal in the project root and run the command below. Do not run another polling agent with the same bot token at the same time.'],
    'COPY':['КОПИРОВАТЬ','COPY'],
    'Создай отдельного тестового бота':['Создайте отдельного тестового бота','Create a separate test bot'],
    'Получи Bot Token через BotFather. Не вставляй токен в публичный GitHub, README или диагностические отчёты.':['Получите токен через BotFather. Не публикуйте его на GitHub, в README или диагностических отчётах.','Get a bot token through BotFather. Never publish it in GitHub, a README or diagnostic reports.'],
    'Настрой pairing и проверь':['Настройте сопряжение и проверьте работу','Configure pairing and test'],
    'Запусти приложение, внеси токен в интерфейсе, выполни сопряжение и проверь сначала безопасные команды `/status`, `/resources`, `/device`.':['Запустите приложение, введите токен в интерфейсе, выполните сопряжение и сначала проверьте безопасные команды `/status`, `/resources` и `/device`.','Launch the app, enter the token in its UI, complete pairing and first test the safe `/status`, `/resources` and `/device` commands.'],
    'Проверь автозапуск':['Проверьте автозапуск','Check autostart'],
    'Он работает после входа пользователя в Windows. Уведомление Online требует pairing, включённой настройки уведомлений и доступа к сети.':['Автозапуск срабатывает после входа пользователя в Windows. Уведомление Online требует сопряжения, включённых уведомлений и доступа к сети.','Autostart runs after the user signs in to Windows. The Online alert requires pairing, enabled notifications and network access.'],
    'Проверено не полностью:':['Проверено не полностью:','Not fully verified:'],
    'Статические проверки: metadata/report 12/12, regression 34/34, log rotation 5/5, monitoring/UI 18/18. Нативные MSVC/MinGW-сборки, установщик, GUI runtime, DPI/tray lifecycle и live Telegram E2E ещё не проверены.':['Статические проверки: metadata/report 12/12, regression 34/34, log rotation 5/5, monitoring/UI 18/18. Нативные сборки, GUI runtime, установщик и Telegram E2E ещё не проверены.','Static checks: metadata/report 12/12, regression 34/34, log rotation 5/5 and monitoring/UI 18/18. Native builds, GUI runtime, installer and Telegram E2E are not verified yet.'],
    'Установка на CachyOS / Arch Linux':['Установка на CachyOS / Arch Linux','Install on CachyOS / Arch Linux'],
    'Linux 0.7.1 Beta. Токен переносится в Secret Service; GUI остаётся отдельной необязательной частью.':['Linux 0.7.1 Beta. Токен переносится в Secret Service; GUI остаётся отдельной необязательной частью.','Linux 0.7.1 Beta. The token is stored through Secret Service; the GUI remains a separate optional component.'],
    'Скачай и распакуй ZIP':['Скачайте и распакуйте ZIP','Download and extract the ZIP'],
    'Используй `NexusPC_Linux_0.5.0_Beta_Source.zip`. Распакуй проект в отдельный каталог.':['Скачайте `NexusPC_Linux_0.5.0_Beta_Source.zip` и распакуйте проект в отдельный каталог.','Download `NexusPC_Linux_0.5.0_Beta_Source.zip` and extract it to a separate directory.'],
    'Открой терминал в корне':['Откройте терминал в корне проекта','Open a terminal in the project root'],
    'Убедись, что установлены компилятор C++, CMake, curl development files, systemd user session и Qt6 Widgets для GUI.':['Убедитесь, что установлены компилятор C++, CMake, файлы разработки curl, пользовательская сессия systemd и Qt6 Widgets для GUI.','Make sure the C++ compiler, CMake, curl development files, a systemd user session and Qt6 Widgets for the GUI are installed.'],
    'Запусти установщик из исходников':['Запустите установщик из исходников','Run the source installer'],
    'Скрипт проверяет зависимости, собирает проект и запускает тесты перед установкой.':['Скрипт проверяет зависимости, собирает проект и запускает тесты перед установкой.','The script checks dependencies, builds the project and runs tests before installation.'],
    'Настрой Telegram':['Настройте Telegram','Configure Telegram'],
    'Введи токен отдельного тестового бота и Telegram User ID через интерфейс. Не передавай секрет через аргументы командной строки.':['Введите токен отдельного тестового бота и Telegram User ID через интерфейс. Не передавайте секрет в аргументах командной строки.','Enter a separate test bot token and Telegram User ID through the interface. Do not pass secrets as command-line arguments.'],
    'Включи автозапуск отдельно':['Включите автозапуск отдельно','Enable autostart separately'],
    'В настройках выбери автозапуск Telegram-агента через user systemd и GUI через XDG Autostart. Это два независимых переключателя.':['В настройках включите автозапуск Telegram-агента через user systemd и GUI через XDG Autostart. Это два независимых параметра.','In Settings, enable Telegram agent autostart through user systemd and GUI autostart through XDG Autostart. These are separate options.'],
    'Проверь журнал':['Проверьте журнал','Check the log'],
    'Используй «Журнал агента» или `journalctl --user -u nexuspc-control.service`. Online/Offline уведомления дополнительно включаются на вкладке Telegram.':['Используйте «Журнал агента» или `journalctl --user -u nexuspc-control.service`. Уведомления Online/Offline дополнительно включаются на вкладке Telegram.','Use the Agent Log or `journalctl --user -u nexuspc-control.service`. Online/Offline alerts must also be enabled on the Telegram tab.'],
    'Ограничение:':['Ограничение:','Limitation:'],
    'CLI собран и проверен. Qt6 GUI не компилировался в исходной release-среде. Токен хранится в config.json с правами 0600 в каталоге 0700, но не зашифрован.':['CLI собран и проверен. Qt6 GUI не компилировался в исходной среде выпуска. Токен хранится в config.json с правами 0600 внутри каталога 0700, но не шифруется.','The CLI was built and tested. The Qt6 GUI was not compiled in the original release environment. The token is stored in config.json with mode 0600 inside a mode 0700 directory, but is not encrypted.'],
    '04 / COMMAND SURFACE':['03 / КОМАНДЫ TELEGRAM','03 / COMMAND SURFACE'],
    'Функции Telegram':['Функции Telegram','Telegram features'],
    'Набор команд и доступность отдельных возможностей различаются между выпусками. Таблица отражает общий контракт последних веток, а не гарантирует присутствие каждой команды в каждом snapshot.':['Набор команд зависит от версии. Таблица описывает последние ветки и не гарантирует наличие каждой команды в каждом архиве.','The available commands vary by release. This table describes the latest branches and does not guarantee that every command exists in every snapshot.'],
    'НАЗНАЧЕНИЕ':['НАЗНАЧЕНИЕ','PURPOSE'],
    'КАТЕГОРИЯ':['КАТЕГОРИЯ','CATEGORY'],
    'Состояние агента и подключение':['Состояние агента и подключения','Agent and connection status'],
    'Сводка ресурсов системы':['Сводка системных ресурсов','System resource summary'],
    'Installation ID и сведения об устройстве (ветки, где реализовано)':['Installation ID и сведения об устройстве (в поддерживаемых ветках)','Installation ID and device information (supported branches)'],
    'Сведения о локальных дисках (Windows 1.4.0+ snapshot)':['Сведения о локальных дисках (снимок Windows 1.4.0+)','Local disk information (Windows 1.4.0+ snapshot)'],
    'Настройка пороговых уведомлений (Windows 1.4.0+ snapshot)':['Настройка пороговых уведомлений (снимок Windows 1.4.0+)','Threshold alert settings (Windows 1.4.0+ snapshot)'],
    'Список процессов (если доступно в сборке)':['Список процессов (если доступно в сборке)','Process list (when supported by the build)'],
    'Скриншот по команде авторизованного пользователя':['Скриншот по запросу авторизованного пользователя','Screenshot requested by the authorized user'],
    'Ограниченные локальные действия с подтверждением':['Ограниченные локальные действия с подтверждением','Restricted local actions with confirmation'],
    'Отмена собственного ожидающего действия, где поддерживается':['Отмена ожидающего действия (если поддерживается)','Cancel a pending action (when supported)'],
    'Список носит справочный характер. Реальные команды смотри в CHANGELOG/README выбранного ZIP. Не используй его как гарантию совместимости между версиями.':['Список справочный. Проверяйте команды в CHANGELOG/README конкретного ZIP: их наличие зависит от версии.','This list is for reference only. Check the CHANGELOG/README in the selected ZIP because command availability depends on the version.'],
    'Linux 0.6.0 → 1.0.0, Relay и Windows 2.0.0 ↗':['Linux 0.6.0 → 1.0.0, Relay и Windows 2.0.0 ↗','Linux 0.6.0 → 1.0.0, Relay and Windows 2.0.0 ↗'],
    'ZIP можно скачать напрямую, а исходный файл и его историю открыть в':['ZIP можно скачать напрямую, а исходный файл и его историю открыть в','Download the ZIP directly, or view the source file and its history in the'],
    'В проверенных пакетах Windows 1.7.0 и Linux 0.7.1 присутствует файл MIT LICENSE. Для конкретного ZIP юридически значимым остаётся текст LICENSE внутри него. Этот раздел кратко объясняет условия, но не заменяет саму лицензию.':['В проверенных пакетах Windows 1.7.0 и Linux 0.7.1 присутствует файл MIT LICENSE. Для конкретного ZIP юридически значимым остаётся текст LICENSE внутри него. Этот раздел кратко объясняет условия, но не заменяет саму лицензию.','The validated Windows 1.7.0 and Linux 0.7.1 packages include an MIT LICENSE file. The LICENSE text inside each ZIP remains authoritative.'],
    '05 / SECURITY MODEL':['04 / МОДЕЛЬ БЕЗОПАСНОСТИ','04 / SECURITY MODEL'],
    'Границы безопасности':['Границы безопасности','Security boundaries'],
    'Система строится вокруг явного сопряжения, списка разрешённых действий и одного владельца Telegram polling на каждый Bot Token.':['В основе системы — явное сопряжение, список разрешённых действий и только один polling-процесс на каждый токен бота.','The system relies on explicit pairing, an allowlist of actions and a single polling process per bot token.'],
    'Только Telegram Bot API':['Только Telegram Bot API','Telegram Bot API only'],
    'Проект использует bot token и Bot API. Он не импортирует пользовательские MTProto-сессии, cookies или Telegram Desktop `tdata`.':['Проект использует токен бота и Bot API. Пользовательские MTProto-сессии, cookies и Telegram Desktop `tdata` не импортируются.','The project uses a bot token and the Bot API. It does not import user MTProto sessions, cookies or Telegram Desktop `tdata`.'],
    'Один авторизованный пользователь':['Один авторизованный пользователь','One authorized user'],
    'Pairing связывает установку с конкретным Telegram-пользователем. Критичные callback требуют проверки владельца и подтверждения.':['Сопряжение связывает установку с конкретным Telegram-пользователем. Критические callback проверяют владельца и требуют подтверждения.','Pairing binds an installation to a specific Telegram user. Critical callbacks validate the owner and require confirmation.'],
    'Никакого удалённого shell':['Никакого удалённого shell','No remote shell'],
    'Не добавлять произвольные PowerShell, CMD, Bash или другие механизмы выполнения команд. Допустимы только явно перечисленные функции.':['Не добавляйте произвольное выполнение PowerShell, CMD, Bash или других команд. Допускаются только явно перечисленные функции.','Do not add arbitrary PowerShell, CMD, Bash or other command execution. Only explicitly listed features are allowed.'],
    'Учитывай конфликт 409':['Учитывайте конфликт 409','Account for HTTP 409 conflicts'],
    'Нельзя использовать один Bot Token в нескольких независимых polling-процессах одновременно. До Relay используй разные токены для разных ПК.':['Один токен бота нельзя одновременно использовать в нескольких независимых polling-процессах. До внедрения Relay используйте отдельный токен для каждого ПК.','A single bot token cannot be used by multiple independent polling processes at the same time. Use a separate token for each PC until Relay is implemented.'],
    'Не публикуй секреты':['Не публикуйте секреты','Do not publish secrets'],
    'Не загружай config.json, Bot Token, Telegram ID, пользовательские логи, скриншоты или тестовые данные в открытый репозиторий.':['Не загружайте config.json, токен бота, Telegram ID, пользовательские журналы, скриншоты или тестовые данные в публичный репозиторий.','Never upload config.json, bot tokens, Telegram IDs, user logs, screenshots or test data to a public repository.'],
    'Не путай статический аудит с тестом':['Не путайте статический аудит с тестированием','Do not confuse static audits with runtime tests'],
    'Проверка исходников и CRC не доказывают, что GUI собран, приложение запускается или Telegram E2E пройден.':['Проверка исходников и CRC не подтверждают успешную сборку GUI, запуск приложения или прохождение Telegram E2E.','Source and CRC checks do not prove that the GUI builds, the application runs or Telegram E2E passes.'],
    '06 / ENGINEERING NOTES':['05 / ИНЖЕНЕРНАЯ ДОКУМЕНТАЦИЯ','05 / ENGINEERING NOTES'],
    'Отчёты и первоисточники':['Отчёты и первоисточники','Reports and source documents'],
    'Ключевые документы из архива проекта. Они содержат детали проверок, найденные дефекты, ограничения и следующие технические этапы.':['Ключевые документы проекта с результатами проверок, найденными дефектами, ограничениями и следующими техническими этапами.','Key project documents covering validation results, known defects, limitations and upcoming engineering milestones.'],
    'Аудит Windows 1.5.5 и Linux 0.3.1':['Аудит Windows 1.5.5 и Linux 0.3.1','Windows 1.5.5 and Linux 0.3.1 audit'],
    'Сравнение версий, lineage, ограничения и план обновлений ↗':['Сравнение версий, история веток, ограничения и план обновлений ↗','Version comparison, branch history, limitations and update plan ↗'],
    'Validation report':['Отчёт о проверке','Validation report'],
    'Проверки CLI, systemd, XDG Autostart и известные ограничения ↗':['Проверки CLI, systemd, XDG Autostart и известные ограничения ↗','CLI, systemd and XDG Autostart checks plus known limitations ↗'],
    'Технический разбор ZCode':['Технический разбор ZCode','ZCode technical review'],
    'Жизненный цикл окна, потоки, pairing, тесты и безопасность ↗':['Жизненный цикл окна, потоки, сопряжение, тесты и безопасность ↗','Window lifecycle, threading, pairing, tests and security ↗'],
    'Повторный аудит':['Повторный аудит','Follow-up audit'],
    'Дополнительные дефекты и результаты повторной проверки ↗':['Дополнительные дефекты и результаты повторной проверки ↗','Additional defects and follow-up validation results ↗'],
    'План следующих обновлений':['План следующих обновлений','Upcoming releases plan'],
    'Архитектура Relay':['Архитектура Relay','Relay architecture'],
    'Устройства, ключи, адресация команд, revoke и критерии готовности ↗':['Устройства, ключи, адресация команд, отзыв доступа и критерии готовности ↗','Devices, keys, command routing, revocation and readiness criteria ↗'],
    'Лицензия и условия использования':['Лицензия и условия использования','License and terms of use'],
    'Что разрешает MIT':['Что разрешает лицензия MIT','What the MIT license allows'],
    'Что важно понимать':['Что важно понимать','What you should know'],
    'Использовать, копировать, изменять, объединять, публиковать, распространять, сублицензировать и продавать копии ПО при сохранении уведомления об авторских правах и текста лицензии.':['Разрешено использовать, копировать, изменять, объединять, публиковать, распространять, сублицензировать и продавать копии ПО при сохранении уведомления об авторских правах и текста лицензии.','You may use, copy, modify, merge, publish, distribute, sublicense and sell copies of the software, provided the copyright notice and license text are retained.'],
    'ПО предоставляется «AS IS», без гарантий. Авторы не несут ответственности в пределах, описанных лицензией. Пользователь отвечает за безопасную настройку, защиту токенов и соблюдение законов.':['ПО предоставляется «AS IS», без гарантий. Ответственность авторов ограничена условиями лицензии. Пользователь отвечает за безопасную настройку, защиту токенов и соблюдение законов.','The software is provided “AS IS”, without warranty. Author liability is limited as described in the license. Users are responsible for safe configuration, token protection and legal compliance.'],
    'NEXUSPC / PROJECT KNOWLEDGE BASE':['NEXUSPC / БАЗА ЗНАНИЙ ПРОЕКТА','NEXUSPC / PROJECT KNOWLEDGE BASE'],
    'RELEASE LINEAGE / ARCHITECTURE':['ИСТОРИЯ ВЕТОК / АРХИТЕКТУРА','RELEASE LINEAGE / ARCHITECTURE'],
    'Не просто версии.':['Не просто версии.','More than version numbers.'],
    'История решений.':['История инженерных решений.','A history of engineering decisions.'],
    'Ветки развивались параллельно. Здесь показано происхождение по архивам и CHANGELOG, а не выдуманная линейная нумерация.':['Ветки развивались параллельно. Здесь показано их происхождение по архивам и CHANGELOG, а не вымышленная линейная последовательность.','The branches evolved in parallel. This timeline follows archive and changelog evidence instead of inventing a linear version sequence.'],
    'HISTORY RANGE':['ПЕРИОД ИСТОРИИ','HISTORY RANGE'],
    '2026 · ARCHIVE SNAPSHOT':['2026 · СНИМОК АРХИВА','2026 · ARCHIVE SNAPSHOT'],
    'Planned / not implemented':['Запланировано / не реализовано','Planned / not implemented'],
    'Исходный Windows C++20 / Win32 проект. Версия в названии отсутствует — номер 1.0.0 не присваиваем.':['Исходный проект Windows на C++20 / Win32. Версия в названии отсутствует, поэтому номер 1.0.0 не присваивается.','The earliest Windows C++20 / Win32 source snapshot. No version appears in its name, so it is not labelled 1.0.0.'],
    'THE PROJECT DIVERGES INTO SEPARATE IMPLEMENTATIONS':['ПРОЕКТ РАЗДЕЛЯЕТСЯ НА НЕЗАВИСИМЫЕ РЕАЛИЗАЦИИ','THE PROJECT DIVERGES INTO SEPARATE IMPLEMENTATIONS'],
    'ZCode implementation':['Реализация ZCode','ZCode implementation'],
    'Аудированная база ZCode. Исправления lifecycle, pairing и тестового контура.':['Аудированная база ZCode. Исправления жизненного цикла, сопряжения и тестового контура.','Audited ZCode baseline with lifecycle, pairing and test-harness fixes.'],
    'MultiBuild, hotfix, audit fixes и обновление Dashboard.':['Серия MultiBuild, hotfix, исправления по аудиту и обновление панели управления.','MultiBuild series, hotfixes, audit fixes and dashboard updates.'],
    'Карточки, типографика, статусные поверхности и размеры окна.':['Карточки, типографика, статусные панели и размеры окна.','Cards, typography, status panels and window sizing.'],
    'Три темы, Settings, анимации, улучшенная инструкция Wake-on-LAN.':['Три темы оформления, настройки, анимации и улучшенная инструкция Wake-on-LAN.','Three themes, Settings, animations and an improved Wake-on-LAN guide.'],
    'Installation ID, /device, /disks, /alerts. Development snapshot, не вся база 1.5.x.':['Installation ID, /device, /disks, /alerts. Снимок разработки, а не полная база 1.5.x.','Installation ID, /device, /disks and /alerts. A development snapshot, not the full 1.5.x baseline.'],
    'Основа 1.3.0 с выборочно перенесённой диагностикой из 1.4.0.':['Основа 1.3.0 с отдельными диагностическими функциями из 1.4.0.','Based on 1.3.0 with selected diagnostics from 1.4.0.'],
    'Открытие папки логов, копирование Installation ID, обновление User-Agent.':['Открытие папки журналов, копирование Installation ID и обновление User-Agent.','Open log folder, copy Installation ID and update User-Agent.'],
    'Online notification retry, проверка Telegram, release packaging.':['Повтор отправки Online-уведомлений, проверка Telegram и упаковка релиза.','Online notification retry, Telegram checks and release packaging.'],
    'Компактное Telegram-меню из пяти разделов, вложенная навигация и Back.':['Компактное Telegram-меню из пяти разделов, вложенная навигация и кнопка Back.','Compact five-section Telegram menu, nested navigation and Back button.'],
    'ВАЖНО:':['ВАЖНО:','IMPORTANT:'],
    '1.5.0 не является буквальным наследником всех исходников 1.4.0. Это подтверждено аудитом и README текущего 1.6.1.':['1.5.0 не является прямым продолжением всех исходников 1.4.0. Это подтверждается аудитом и README версии 1.6.1.','Version 1.5.0 is not a direct continuation of every 1.4.0 source file. This is documented in the audit and the 1.6.1 README.'],
    'Claude implementation':['Реализация Claude','Claude implementation'],
    'Отдельная реализация · собственные исходники и UI':['Независимая реализация с собственными исходниками и интерфейсом','Independent implementation with its own source and UI'],
    'MultiBuild: исправления интерфейса, потоков, сборки и UX.':['MultiBuild: исправления интерфейса, потоков, сборки и UX.','MultiBuild: UI, threading, build and UX fixes.'],
    'Вертикальная навигация, карточный Dashboard, адаптивная раскладка и DPI.':['Вертикальная навигация, панель управления на карточках, адаптивная компоновка и DPI.','Vertical navigation, card-based dashboard, responsive layout and DPI support.'],
    'Экспериментальная переработка Win32 GUI. Не замена ZCode 1.6.1.':['Экспериментальная переработка Win32 GUI. Не заменяет ZCode 1.6.1.','Experimental Win32 GUI redesign. It does not replace ZCode 1.6.1.'],
    'Independent Linux implementation':['Независимая реализация для Linux','Independent Linux implementation'],
    'Первый Linux source snapshot; отдельно есть Debian 13 x86-64 bundle.':['Первый снимок исходников Linux; отдельно доступен пакет для Debian 13 x86-64.','First Linux source snapshot; a separate Debian 13 x86-64 bundle is also available.'],
    'Qt6 GUI, Dashboard, настройки, процессы и security audit.':['Qt6 GUI, панель управления, настройки, процессы и аудит безопасности.','Qt6 GUI, dashboard, settings, process view and security audit.'],
    'Network, resource alerts и lifecycle notifications.':['Сеть, уведомления о ресурсах и событиях жизненного цикла.','Network, resource alerts and lifecycle notifications.'],
    'Настройки GUI, темы, частота обновления и завершение агента.':['Настройки GUI, темы, частота обновления и корректное завершение агента.','GUI settings, themes, refresh interval and agent shutdown.'],
    'Единый lifecycle между GUI и systemd, диагностика и installer.':['Единый жизненный цикл GUI и systemd, диагностика и установщик.','Unified GUI and systemd lifecycle, diagnostics and installer.'],
    '0.4.2 + HF1':['0.4.2 + HF1','0.4.2 + HF1'],
    'Компактное Telegram-меню; hotfix исправляет недостающие объявления systemd state.':['Компактное Telegram-меню; hotfix исправляет отсутствующие объявления состояния systemd.','Compact Telegram menu; hotfix adds missing systemd state declarations.'],
    'Автозапуск агента и GUI независимо, журнал агента, диагностика HTTP 409.':['Независимый автозапуск агента и GUI, журнал агента и диагностика HTTP 409.','Independent agent and GUI autostart, agent log and HTTP 409 diagnostics.'],
    'ТЕХНИЧЕСКОЕ ОГРАНИЧЕНИЕ:':['ТЕХНИЧЕСКОЕ ОГРАНИЧЕНИЕ:','TECHNICAL LIMITATION:'],
    'Linux 0.5.0 CLI собирался и тестировался. Qt6 GUI не компилировался в исходной release-среде; токен пока хранится в JSON без шифрования.':['CLI Linux 0.5.0 собирался и тестировался. Qt6 GUI не компилировался в исходной среде выпуска; токен хранится в JSON без шифрования.','The Linux 0.5.0 CLI was built and tested. The Qt6 GUI was not compiled in the original release environment; the token is stored in JSON without encryption.'],
    'NEXT / NOT YET IMPLEMENTED':['СЛЕДУЮЩИЕ ЭТАПЫ / ЕЩЁ НЕ РЕАЛИЗОВАНО','NEXT / NOT YET IMPLEMENTED'],
    'Куда проект движется':['Куда движется проект','Project direction'],
    'Дорожная карта — план, а не список уже существующих функций.':['Дорожная карта описывает планы, а не уже реализованные функции.','The roadmap lists plans, not features that are already implemented.'],
    'Device identity & settings':['Идентификация устройства и настройки','Device identity & settings'],
    'Installation ID NXC-, единая карточка устройства, polish настроек и проверка systemd без подвисания GUI.':['Installation ID формата NXC-, единая карточка устройства, доработка настроек и проверка systemd без зависания GUI.','NXC-style Installation ID, a unified device card, settings polish and systemd checks without GUI freezes.'],
    'Secret Service / KWallet':['Secret Service / KWallet','Secret Service / KWallet'],
    'Перенос Bot Token в системное хранилище секретов с миграцией и безопасным fallback.':['Перенос токена бота в системное хранилище секретов с миграцией и безопасным резервным вариантом.','Move the bot token to the system secret store with migration and a safe fallback.'],
    'Stabilization':['Стабилизация','Stabilization'],
    'Сборки Qt6, CachyOS/KDE runtime, установка/обновление, Telegram E2E и функциональный паритет.':['Сборки Qt6, проверка CachyOS/KDE, установка и обновление, Telegram E2E и функциональный паритет.','Qt6 builds, CachyOS/KDE runtime checks, install/update, Telegram E2E and feature parity.'],
    'Первая фаза Relay':['Первая фаза Relay','Relay phase one'],
    'Единый Telegram ingress, реестр устройств, исходящие TLS-соединения, адресация команд, pairing и revoke. Сначала Linux-узлы.':['Единая точка входа Telegram, реестр устройств, исходящие TLS-соединения, маршрутизация команд, сопряжение и отзыв доступа. Сначала — Linux-узлы.','A single Telegram ingress, device registry, outbound TLS connections, command routing, pairing and revocation. Linux nodes first.'],
    'Windows Relay client':['Клиент Relay для Windows','Windows Relay client'],
    'Подключение Windows-агента к тому же Relay-протоколу после Linux-фазы.':['Подключение Windows-агента к тому же протоколу Relay после Linux-этапа.','Connect the Windows agent to the same Relay protocol after the Linux phase.'],
    'Application language switch':['Переключение языка приложений','Application language switch'],
    'Настройка RU/EN в интерфейсах приложений и Telegram-ответах с сохранением выбора пользователя.':['Выбор RU/EN для окон приложений и ответов Telegram с сохранением предпочтения пользователя.','RU/EN selection for app interfaces and Telegram replies, with the preference saved for each user.'],
    'One Telegram ingress. Multiple authenticated nodes.':['Одна точка входа Telegram. Несколько авторизованных узлов.','One Telegram ingress. Multiple authenticated nodes.'],
    'До появления Relay нельзя запускать несколько polling-агентов с одним Bot Token. Используй отдельный токен на каждый ПК. Relay должен принимать только адресованные ему команды и не добавлять удалённый shell.':['До появления Relay нельзя запускать несколько polling-агентов с одним токеном бота. Используйте отдельный токен для каждого ПК. Relay должен принимать только адресованные ему команды и не добавлять удалённый shell.','Until Relay exists, do not run multiple polling agents with one bot token. Use a separate token for each PC. Relay must accept only addressed commands and must not introduce a remote shell.'],
    'SOURCE REGISTRY / DOWNLOADS':['РЕЕСТР ИСХОДНИКОВ / ЗАГРУЗКИ','SOURCE REGISTRY / DOWNLOADS'],
    'Каждый архив.':['Каждый архив.','Every archive.'],
    'На своём месте.':['На своём месте.','In its place.'],
    'Каталог отсортирован от старых архивных записей к новым по дате их сохранения в библиотеке. Дата на карточке — дата появления записи в архиве, а не обязательно дата создания сборки. Повторные загрузки объединены по SHA-256, исходные имена сохранены.':['Каталог отсортирован от старых записей к новым по дате сохранения в библиотеке. Дата карточки показывает появление записи в архиве, а не обязательно дату сборки. Дубликаты объединены по SHA-256, исходные имена сохранены.','The catalog is sorted by the date each archive was saved to the library. Card dates indicate when an archive entry appeared, not necessarily when a build was created. Duplicate uploads are grouped by SHA-256; original filenames are preserved.'],
    'UNIQUE CONTENTS':['УНИКАЛЬНЫЕ ФАЙЛЫ','UNIQUE CONTENTS'],
    '50 downloadable archives':['50 архивов для загрузки','50 downloadable archives'],
    'Только проверенные публичные архивы.':['Только проверенные публичные архивы.','Verified public archives only.'],
    'В каталоге представлены 50 уникальных ZIP. Устаревшие и служебные пакеты с исполняемыми файлами, кэшем и тестовыми данными исключены из публичной раздачи.':['В каталоге представлены 50 уникальных ZIP. Устаревшие и служебные пакеты с исполняемыми файлами, кэшем и тестовыми данными исключены из публичной раздачи.','The catalog contains 50 unique ZIP archives. Outdated or internal packages containing executables, caches and test data are excluded from public downloads.'],
    'Все':['Все','All'],
    'Origin':['Оригинал','Origin'],
    '● 50 AVAILABLE DOWNLOADS':['● 50 ДОСТУПНЫХ АРХИВОВ','● 50 AVAILABLE DOWNLOADS'],
    '50 ITEMS SHOWN':['ПОКАЗАНО 50 ФАЙЛОВ','50 ITEMS SHOWN'],
    'OLDEST → NEWEST · HASH-VERIFIED':['ОТ СТАРЫХ К НОВЫМ · SHA-256 ПРОВЕРЕН','OLDEST → NEWEST · HASH-VERIFIED'],
    'Ничего не найдено':['Ничего не найдено','No results found'],
    'Измени поиск или фильтр.':['Измените запрос или фильтр.','Try another search or filter.'],
    'Публичный каталог:':['Публичный каталог:','Public catalog:'],
    'официальном репозитории NexusPC ↗':['официальном репозитории NexusPC ↗','official NexusPC repository ↗'],
    '. Исторические дубликаты объединены по SHA-256. Непроверенные и служебные пакеты в публичную выдачу не включены.':['. Исторические дубликаты объединены по SHA-256. Непроверенные и служебные пакеты не публикуются.','. Historical duplicates are grouped by SHA-256. Unverified and internal packages are not published.'],
    'LATEST SOURCE PACKAGES':['ПОСЛЕДНИЕ ПАКЕТЫ ИСХОДНИКОВ','LATEST SOURCE PACKAGES'],
    'Актуальные файлы':['Актуальные файлы','Current packages'],
    'Включены в этот комплект и скачиваются без GitHub.':['Входят в этот комплект и скачиваются напрямую, без GitHub.','Included in this bundle and available as direct downloads without GitHub.'],
    '228 KB · SHA-256 verified · pre-release':['228 KB · SHA-256 проверен · предварительный релиз','228 KB · SHA-256 verified · pre-release'],
    '120 KB · SHA-256 verified':['120 KB · SHA-256 проверен','120 KB · SHA-256 verified'],
    '115 KB · source + validation + checksums':['115 KB · исходники + проверка + контрольные суммы','115 KB · source + validation + checksums'],
    '92 KB · SHA-256 verified':['92 KB · SHA-256 проверен','92 KB · SHA-256 verified'],
    'NEXUSPC PROJECT HUB · 01 DEC 2026':['NEXUSPC PROJECT HUB · 30 НОЯБРЯ 2026','NEXUSPC PROJECT HUB · 01 DEC 2026'],
    'BUILT FOR CLARITY, NOT HYPE.':['СОЗДАНО РАДИ ЯСНОСТИ, А НЕ ХАЙПА.','BUILT FOR CLARITY, NOT HYPE.'],

    '02 / MOBILE CLIENTS · PLANNED':['02 / МОБИЛЬНЫЕ КЛИЕНТЫ · ПЛАН','02 / MOBILE CLIENTS · PLANNED'],
    'Android и iOS: управление в кармане':['Android и iOS: управление в кармане','Android and iOS, in your pocket'],
    'Android/iOS планируются после Linux Relay 1.5.0 и Windows Relay client 2.0.0. Сейчас мобильные приложения ещё не реализованы и сборки не выпущены.':['Android/iOS планируются после Linux Relay 1.5.0 и Windows Relay client 2.0.0. Сейчас мобильные приложения ещё не реализованы и сборки не выпущены.','Android/iOS are planned after Linux Relay 1.5.0 and the Windows Relay client 2.0.0. Mobile apps have not been implemented or released yet.'],
    'ANDROID · TARGET 1.0.0':['ANDROID · ЦЕЛЬ 1.0.0','ANDROID · TARGET 1.0.0'],
    'Android client':['Клиент Android','Android client'],
    'Панель для списка ПК, состояния CPU/RAM/GPU, температуры, дисков, истории уведомлений и подтверждения ограниченных действий.':['Панель со списком ПК, состоянием CPU/RAM/GPU, температурами и дисками, историей уведомлений и подтверждением ограниченных действий.','A dashboard for PC lists, CPU/RAM/GPU status, temperatures, disks, notification history and confirmation of restricted actions.'],
    'APK FIRST · GOOGLE PLAY LATER':['СНАЧАЛА APK · ПОЗЖЕ GOOGLE PLAY','APK FIRST · GOOGLE PLAY LATER'],
    'IOS · TARGET 1.0.0':['IOS · ЦЕЛЬ 1.0.0','IOS · TARGET 1.0.0'],
    'iPhone client':['Клиент iPhone','iPhone client'],
    'Тот же набор функций через общий API, системное хранение ключей в Keychain и push-уведомления через APNs.':['Те же функции через общий API, безопасное хранение ключей в Keychain и push-уведомления через APNs.','The same features through the shared API, secure key storage in Keychain and push notifications through APNs.'],
    'TESTFLIGHT · APP STORE RELEASE':['TESTFLIGHT · ПУБЛИКАЦИЯ В APP STORE','TESTFLIGHT · APP STORE RELEASE'],
    'SHARED CONTROL API':['ЕДИНЫЙ API УПРАВЛЕНИЯ','SHARED CONTROL API'],
    'Один контракт для всех клиентов':['Единый контракт для всех клиентов','One contract for every client'],
    'Сначала Linux проходит Relay/multi-device этапы 1.1.0–1.5.0, затем Windows подключается как Relay client в 2.0.0. После этого можно фиксировать общий мобильный API.':['Сначала Linux 2.0.0 и Windows 2.5.0 должны согласовать Relay, сопряжение, реестр устройств, разрешения, статусы и отзыв доступа.','Linux 2.0.0 and Windows 2.5.0 must first agree on Relay, pairing, device registry, permissions, status and access revocation.'],
    'NO BOT TOKEN IN MOBILE APP':['ТОКЕН БОТА НЕ ХРАНИТСЯ В МОБИЛЬНОМ КЛИЕНТЕ','NO BOT TOKEN IN MOBILE APP'],
    'SECURITY GATE':['ТРЕБОВАНИЯ БЕЗОПАСНОСТИ','SECURITY GATE'],
    'HTTPS/TLS · уникальные ключи на устройство · QR/одноразовое сопряжение · revoke/rotation · подтверждение критичных действий · никаких произвольных команд':['HTTPS/TLS · уникальные ключи на каждое устройство · QR/одноразовое сопряжение · отзыв и ротация ключей · подтверждение критичных действий · без произвольного выполнения команд','HTTPS/TLS · unique per-device keys · QR/one-time pairing · key revocation and rotation · confirmation for critical actions · no arbitrary command execution'],
    'Stable node API':['Стабильный API узлов','Stable node API'],
    'Unified Windows API':['Единый API Windows','Unified Windows API'],
    'Android mobile client':['Мобильный клиент Android','Android mobile client'],
    'iOS mobile client':['Мобильный клиент iOS','iOS mobile client'],
    'PLANNED · AFTER API GATE':['ЗАПЛАНИРОВАНО · ПОСЛЕ ГОТОВНОСТИ API','PLANNED · AFTER API GATE'],
    'Мобильный релиз не начинается с пустого API':['Мобильный релиз не начинается с пустого API','Mobile releases do not start on an unfinished API'],
    'Публичные Android/iOS сборки планируются после Linux Relay 1.5.0 и Windows 2.0.0. Номер Android/iOS 1.0.0 является целевым и не означает, что APK или iOS-приложение уже существуют.':['Публичные сборки Android/iOS планируются после готовности Linux 2.0.0 и Windows 2.5.0. Номер 1.0.0 является целевым и не означает, что APK или iOS-приложение уже существует.','Public Android/iOS builds are planned after Linux 2.0.0 and Windows 2.5.0 are ready. Version 1.0.0 is a target, not a claim that an APK or iOS app already exists.'],
    'latest published ZIP':['последний опубликованный ZIP','latest published ZIP'],
    'Android и iOS: план мобильных клиентов':['Android и iOS: план мобильных клиентов','Android and iOS mobile client roadmap'],
    'Relay gate Linux 1.5.0 / Windows 2.0.0, функции и модель безопасности ↗':['Этапы API Windows 2.5.0 / Linux 2.0.0, функции и безопасность ↗','Windows 2.5.0 / Linux 2.0.0 API gates, features and security model ↗'],

    'Документация':['Документация','Documentation'],
    'История':['История','History'],
    'Архивы':['Архивы','Archives'],
    'Windows 1.7.0':['Windows 1.7.0','Windows 1.7.0'],
    'Linux 0.7.1 Beta':['Linux 0.7.1 Beta','Linux 0.7.1 Beta'],
    'Статические проверки: metadata/report 12/12, regression 34/34, log rotation 5/5, monitoring/UI 18/18. Нативные сборки, GUI runtime, установщик и Telegram E2E ещё не проверены.':['Статические проверки: metadata/report 12/12, regression 34/34, log rotation 5/5, monitoring/UI 18/18. Нативные сборки, GUI runtime, установщик и Telegram E2E ещё не проверены.','Static checks: metadata/report 12/12, regression 34/34, log rotation 5/5 and monitoring/UI 18/18. Native builds, GUI runtime, installer and Telegram E2E are not verified yet.'],
    'C++20 CLI agent · optional Qt6 GUI · systemd user service':['C++20 CLI agent · optional Qt6 GUI · systemd user service','C++20 CLI agent · optional Qt6 GUI · systemd user service'],
    'One control layer.':['Единый центр управления.','One control layer.'],
    '50 downloadable archives':['50 архивов для загрузки','50 downloadable archives'],
    'SOURCE PRE-RELEASE · NOT A BINARY':['ИСХОДНИКИ · НЕ ГОТОВЫЙ EXE','SOURCE PRE-RELEASE · NOT A BINARY'],
    'PROTOCOL KIT · CONTRACT DRAFT':['PROTOCOL KIT · ЧЕРНОВИК КОНТРАКТА','PROTOCOL KIT · CONTRACT DRAFT'],
    'Документы':['Документы','Docs'],
    'История':['История','Roadmap'],
    'Архивы':['Архивы','Archive'],
    'План следующих обновлений':['План следующих обновлений','Next release plan'],
    'Полная дорожная карта':['Полная дорожная карта','Full roadmap'],
    'Текущее состояние веток':['Текущее состояние веток','Current branch status'],
    'Проверка исходников':['Проверка исходников','Source review'],
    'Статические проверки: metadata/report 12/12, regression 34/34, log rotation 5/5, monitoring/UI 18/18. Нативные сборки, GUI runtime, установщик и Telegram E2E ещё не проверены.':['Статические проверки: metadata/report 12/12, regression 34/34, log rotation 5/5, monitoring/UI 18/18. Нативные сборки, GUI runtime, установщик и Telegram E2E ещё не проверены.','Static checks: metadata/report 12/12, regression 34/34, log rotation 5/5 and monitoring/UI 18/18. Native builds, GUI runtime, installer and Telegram E2E are not verified yet.'],
    '0.7.1 остаётся Beta. Статические проверки и CLI smoke не заменяют production libsecret build, реальные D-Bus/keyring тесты, Qt6 GUI runtime и Telegram E2E. Secret Service migration не создаёт plaintext fallback.':['0.7.1 остаётся Beta. Статические проверки и CLI smoke не заменяют production libsecret build, реальные D-Bus/keyring тесты, Qt6 GUI runtime и Telegram E2E. Secret Service migration не создаёт plaintext fallback.','0.7.1 remains Beta. Static checks and CLI smoke tests do not replace a production libsecret build, real D-Bus/keyring tests, Qt6 GUI runtime or Telegram E2E. Secret Service migration does not create a plaintext fallback.'],
    'Закрыть регрессии DPAPI, pairing, polling, tray, autostart, DPI, логирования и безопасного support report. Нужны MSVC/MinGW build и Windows runtime.':['Закрыть регрессии DPAPI, pairing, polling, tray, autostart, DPI, логирования и безопасного support report. Нужны MSVC/MinGW build и Windows runtime.','Close regressions in DPAPI, pairing, polling, tray, autostart, DPI, logging and the redacted support report. MSVC/MinGW builds and Windows runtime validation are required.'],
    'Зафиксировать границу local agent, allowlisted capabilities и transport adapter. Relay в эту версию не входит.':['Зафиксировать границу local agent, allowlisted capabilities и transport adapter. Relay в эту версию не входит.','Define the local-agent boundary, allowlisted capabilities and transport-adapter interface. Relay is not part of this version.'],
    'Production libsecret build, GNOME Keyring/KDE Wallet D-Bus runtime, безопасная миграция и реальная сборка Qt6 GUI.':['Production libsecret build, GNOME Keyring/KDE Wallet D-Bus runtime, безопасная миграция и реальная сборка Qt6 GUI.','Production libsecret build, GNOME Keyring/KDE Wallet D-Bus runtime, safe migration and a real Qt6 GUI build.'],
    'Installer lifecycle, systemd/XDG, recovery, desktop runtime, Telegram E2E и полный acceptance checklist до stable.':['Installer lifecycle, systemd/XDG, recovery, desktop runtime, Telegram E2E и полный acceptance checklist до stable.','Installer lifecycle, systemd/XDG, recovery, desktop runtime, Telegram E2E and a complete acceptance checklist before stable.'],
    'Сравнить WebSocket и gRPC на одинаковом mock workflow. Зафиксировать ADR, TLS identity, auth handshake, framing, replay и key rotation.':['Сравнить WebSocket и gRPC на одинаковом mock workflow. Зафиксировать ADR, TLS identity, auth handshake, framing, replay и key rotation.','Compare WebSocket and gRPC against the same mock workflow. Record an ADR covering TLS identity, authentication handshake, framing, replay protection and key rotation.'],
    'Два тестовых клиента, pairing challenge/proof, одноразовое потребление кода, ACL, revoke, reconnect и негативные проверки.':['Два тестовых клиента, pairing challenge/proof, одноразовое потребление кода, ACL, revoke, reconnect и негативные проверки.','Two test clients, pairing challenge/proof, one-time code consumption, ACL, revocation, reconnect and negative tests.'],
    'Центральный Telegram ingress, реестр устройств, outbound TLS, per-device pairing, ACL, revoke, audit и multi-user E2E.':['Центральный Telegram ingress, реестр устройств, outbound TLS, per-device pairing, ACL, revoke, audit и multi-user E2E.','Central Telegram ingress, device registry, outbound TLS, per-device pairing, ACL, revocation, audit and multi-user E2E.'],
    'Подключить Windows к согласованному Relay протоколу и единой точке Telegram polling, сохранив DPAPI и подтверждения.':['Подключить Windows к согласованному Relay протоколу и единой точке Telegram polling, сохранив DPAPI и подтверждения.','Connect Windows to the agreed Relay protocol and single Telegram polling ingress while retaining DPAPI and confirmation flows.'],
    'Список устройств, мониторинг, диагностика, уведомления, revoke и подтверждение ограниченных действий после готовности Relay.':['Список устройств, мониторинг, диагностика, уведомления, revoke и подтверждение ограниченных действий после готовности Relay.','Device list, monitoring, diagnostics, notifications, revocation and confirmation of restricted actions after Relay is ready.'],
    'Общий API, хранение секретов в Keychain, APNs и проверка фоновых ограничений после готовности Relay.':['Общий API, хранение секретов в Keychain, APNs и проверка фоновых ограничений после готовности Relay.','Shared API, Keychain secret storage, APNs and background-execution constraint testing after Relay is ready.'],
    'Отдельный локальный агент на общем протоколе с нативной моделью прав, без копирования Windows/Linux системной логики.':['Отдельный локальный агент на общем протоколе с нативной моделью прав, без копирования Windows/Linux системной логики.','A separate local agent on the shared protocol with a native permission model, not a copy of Windows/Linux system internals.'],
    'Публичные Android/iOS сборки планируются после Linux Relay 1.5.0 и Windows 2.0.0. Номер Android/iOS 1.0.0 является целевым и не означает, что APK или iOS-приложение уже существуют.':['Публичные Android/iOS сборки планируются после Linux Relay 1.5.0 и Windows 2.0.0. Номер Android/iOS 1.0.0 является целевым и не означает, что APK или iOS-приложение уже существуют.','Public Android/iOS builds are planned after Linux Relay 1.5.0 and Windows 2.0.0. Version 1.0.0 is a target, not a claim that an APK or iOS app already exists.'],
    'Ранняя версия плана до Linux 0.7.1; актуальная дорожная карта находится выше ↗':['Ранняя версия плана до Linux 0.7.1; актуальная дорожная карта находится выше ↗','An earlier plan predating Linux 0.7.1; see the current roadmap above ↗'],
    'Скопировано в буфер обмена':['Скопировано в буфер обмена','Copied to clipboard']
  };
  const originalText = new WeakMap();
  function t(value) {
    const pair = I18N[value];
    return pair ? pair[state.lang === 'en' ? 1 : 0] : value;
  }
  function translateStaticText() {
    const walker = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT);
    let node;
    while ((node = walker.nextNode())) {
      const parent = node.parentElement;
      if (!parent || parent.closest('script,style,code,pre,textarea')) continue;
      if (!originalText.has(node)) originalText.set(node, node.nodeValue);
      const source = originalText.get(node);
      const trimmed = source.trim();
      if (!trimmed) continue;
      const translated = t(trimmed);
      if (translated === trimmed) {
        node.nodeValue = source;
      } else {
        const leading = source.match(/^\s*/)?.[0] || '';
        const trailing = source.match(/\s*$/)?.[0] || '';
        node.nodeValue = leading + translated + trailing;
      }
    }
    document.documentElement.lang = state.lang;
    document.title = state.lang === 'en' ? 'NexusPC Project Hub — Documentation & Releases' : 'NexusPC Project Hub — Документация и релизы';
    const description = $('meta[name="description"]');
    if (description) description.content = state.lang === 'en' ? 'NexusPC project documentation, development history, roadmap and source archives for Windows and Linux.' : 'Документация NexusPC, история разработки, дорожная карта и архивы исходников Windows и Linux.';
    const mainNav = $('nav[aria-label]');
    if (mainNav) mainNav.setAttribute('aria-label', state.lang === 'en' ? 'Main navigation' : 'Основная навигация');
    const heading = $('#tab-' + state.tab);
    if (heading && $('#top-title')) $('#top-title').textContent = t(heading.dataset.title || 'DOCUMENTATION');
    const search = $('#archive-search');
    if (search) search.placeholder = state.lang === 'en' ? 'Search by version, filename or SHA-256…' : 'Поиск по версии, имени или SHA-256…';
    const toggle = $('#language-toggle');
    if (toggle) {
      toggle.textContent = state.lang === 'en' ? 'RU' : 'EN';
      toggle.setAttribute('aria-label', state.lang === 'en' ? 'Switch to Russian' : 'Переключить на английский');
      toggle.setAttribute('title', state.lang === 'en' ? 'Switch to Russian' : 'Переключить на английский');
    }
  }
  function setLanguage(language) {
    state.lang = language === 'en' ? 'en' : 'ru';
    try { localStorage.setItem('NEXUSPC_LANG', state.lang); } catch {}
    translateStaticText();
    renderArchive();
  }
  const toastNode = $('#toast');
  let toastTimer;

  function toast(message) {
    if (!toastNode) return;
    toastNode.textContent = message;
    toastNode.classList.add('show');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => toastNode.classList.remove('show'), 2200);
  }
  function escapeHtml(value) {
    return String(value ?? '').replace(/[&<>"']/g, char => ({
      '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'
    })[char]);
  }
  async function copyText(value) {
    try {
      await navigator.clipboard.writeText(value);
    } catch {
      const area = document.createElement('textarea');
      area.value = value;
      area.style.position = 'fixed';
      area.style.opacity = '0';
      document.body.append(area);
      area.select();
      document.execCommand('copy');
      area.remove();
    }
    toast(t('Скопировано в буфер обмена'));
  }
  const repoRoot = String(data.github?.repoRoot || 'https://github.com/DLAutyba/NexusPC').replace(/\/+$/, '');
  const branch = String(data.github?.branch || 'main');
  function githubBlob(path) {
    if (!path) return repoRoot;
    const safePath = path.split('/').map(encodeURIComponent).join('/');
    return `${repoRoot}/blob/${encodeURIComponent(branch)}/${safePath}`;
  }
  function setTab(name) {
    if (!['docs', 'roadmap', 'archive'].includes(name)) name = 'docs';
    state.tab = name;
    $$('.tab').forEach(section => section.classList.toggle('active', section.id === `tab-${name}`));
    $$('.nav-item[data-tab]').forEach(button => { const active = button.dataset.tab === name; button.classList.toggle('active', active); if (active) button.setAttribute('aria-current', 'page'); else button.removeAttribute('aria-current'); });
    const heading = $(`#tab-${name}`);
    if (heading && $('#top-title')) $('#top-title').textContent = t(heading.dataset.title || 'DOCUMENTATION');
    history.replaceState(null, '', `#${name}`);
    if (name === 'archive') renderArchive();
    window.scrollTo({ top: 0, behavior: 'smooth' });
    $('#sidebar')?.classList.remove('mobile-open');
  }
  $$('[data-tab]').forEach(button => button.addEventListener('click', () => {
    setTab(button.dataset.tab);
    if (button.dataset.filter) setFilter(button.dataset.filter);
  }));
  window.addEventListener('hashchange', () => setTab(location.hash.slice(1)));

  // Platform-specific quick-start switch.
  $$('[data-guide]').forEach(button => button.addEventListener('click', () => {
    state.guide = button.dataset.guide;
    $$('[data-guide]').forEach(item => item.classList.toggle('active', item === button));
    $('#guide-windows')?.classList.toggle('hidden', state.guide !== 'windows');
    $('#guide-linux')?.classList.toggle('hidden', state.guide !== 'linux');
  }));
  $$('[data-copy]').forEach(button => button.addEventListener('click', () => copyText(button.dataset.copy)));

  // Public archive: search, filters, direct downloads and read-only GitHub source links.
  const records = (data.archive || []).filter(record => record.included === true);
  if ($('#stat-unique')) $('#stat-unique').textContent = String(records.length);
  if ($('#archive-total')) $('#archive-total').textContent = String(records.length);
  if ($('#count-all')) $('#count-all').textContent = String(records.length);
  $('#archive-search')?.addEventListener('input', event => {
    state.search = event.target.value.toLowerCase().trim();
    renderArchive();
  });
  $$('#archive-filters [data-filter]').forEach(button => button.addEventListener('click', () => setFilter(button.dataset.filter)));
  function setFilter(value) {
    state.filter = value;
    $$('#archive-filters [data-filter]').forEach(button => button.classList.toggle('active', button.dataset.filter === value));
    renderArchive();
  }
  function formatBytes(bytes) {
    return bytes >= 1024 * 1024 ? `${(bytes / 1024 / 1024).toFixed(2)} MB` : `${Math.round(bytes / 1024)} KB`;
  }
  function formatDate(value) {
    if (!value) return 'DATE NOT RECORDED';
    const date = new Date(value);
    if (Number.isNaN(date.getTime())) return 'DATE NOT RECORDED';
    const dateOnly = !String(value).includes('T');
    return date.toLocaleString(state.lang === 'en' ? 'en-GB' : 'ru-RU', dateOnly ? { day: '2-digit', month: 'short', year: 'numeric', timeZone: 'Europe/Berlin' } : { day: '2-digit', month: 'short', hour: '2-digit', minute: '2-digit', timeZone: 'Europe/Berlin' });
  }
  function renderArchive() {
    const container = $('#archive-list');
    if (!container) return;
    const visible = records.filter(record => {
      const familyMatch = state.filter === 'all' || record.family === state.filter;
      const haystack = [record.name, record.platform, record.sha256].join(' ').toLowerCase();
      return familyMatch && (!state.search || haystack.includes(state.search));
    });
    if ($('#archive-shown')) $('#archive-shown').textContent = state.lang === 'en' ? `${visible.length} ITEMS SHOWN` : `ПОКАЗАНО: ${visible.length}`;
    const status = $('.archive-status span:first-child');
    if (status) status.textContent = state.lang === 'en' ? `● ${records.length} AVAILABLE DOWNLOADS` : `● ${records.length} ДОСТУПНЫХ АРХИВОВ`;
    const order = $('.archive-status span:last-child');
    if (order) order.textContent = state.lang === 'en' ? 'OLDEST → NEWEST · HASH-VERIFIED' : 'ОТ СТАРЫХ К НОВЫМ · SHA-256 ПРОВЕРЕН';
    $('#archive-empty')?.classList.toggle('hidden', visible.length !== 0);
    container.innerHTML = visible.map(record => {
      const fileLink = record.localPath ? encodeURI(record.localPath) : '';
      const sourceLink = githubBlob(record.repoPath);
      const category = state.lang === 'en'
        ? (record.family === 'linux' ? 'LINUX SOURCE' : record.family === 'claude' ? 'CLAUDE EXPERIMENT' : record.family === 'original' ? 'ORIGINAL SNAPSHOT' : 'ZCODE SOURCE')
        : (record.family === 'linux' ? 'ИСХОДНИКИ LINUX' : record.family === 'claude' ? 'ЭКСПЕРИМЕНТ CLAUDE' : record.family === 'original' ? 'ОРИГИНАЛЬНЫЙ СНИМОК' : 'ИСХОДНИКИ ZCODE');
      const copies = record.copies > 1 ? (state.lang === 'en' ? ` · ${record.copies} identical uploads` : ` · ${record.copies} одинаковых копий`) : '';
      return `<article class="archive-item">
        <div class="archive-file"><div class="file-type">ZIP</div><div class="file-name-wrap">
          <span class="file-name" title="${escapeHtml(record.name)}">${escapeHtml(record.name)}</span>
          <div class="file-meta">${formatDate(record.createdAt)} · ${formatBytes(record.bytes)} · ${record.entries} files · ${escapeHtml(category)}${copies}</div>
        </div></div>
        <div class="archive-platform">${escapeHtml(record.platform)}<small>${escapeHtml(record.repoPath)}</small></div>
        <div class="archive-hash" title="${escapeHtml(record.sha256)}">SHA ${escapeHtml(record.sha256.slice(0, 16))}…</div>
        <div class="archive-actions">
          ${fileLink ? `<a class="mini-action" href="${fileLink}" download>${state.lang === 'en' ? 'DOWNLOAD ↓' : 'СКАЧАТЬ ↓'}</a>` : ''}
          <a class="mini-action" href="${sourceLink}" target="_blank" rel="noopener noreferrer">${state.lang === 'en' ? 'SOURCE ↗' : 'ИСХОДНИК ↗'}</a>
        </div>
      </article>`;
    }).join('');
  }
  renderArchive();
  $('#language-toggle')?.addEventListener('click', () => setLanguage(state.lang === 'ru' ? 'en' : 'ru'));
  translateStaticText();
  renderArchive();
  if (location.hash) setTab(location.hash.slice(1));
})();
