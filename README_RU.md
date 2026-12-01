<div align="center">

# NexusPC

**Кроссплатформенный проект локального мониторинга и ограниченного управления ПК через Telegram Bot API.**

[![Repository import and validation](https://img.shields.io/github/actions/workflow/status/DLAutyba/NexusPC/import-nexuspc-archive.yml?branch=main&label=синхронизация%20репозитория)](https://github.com/DLAutyba/NexusPC/actions)
![Windows](https://img.shields.io/badge/Windows-1.7.0%20source%20pre--release-2563eb)
![Linux](https://img.shields.io/badge/Linux-0.7.1%20Beta-0891b2)
![Protocol Kit](https://img.shields.io/badge/Protocol%20Kit-0.2.1%20draft-64748b)
![License](https://img.shields.io/badge/license-MIT-64748b)

[Сайт проекта](https://nexusypc.pages.dev/) · [Документация](website/index.html) · [Дорожная карта](ROADMAP_RU.md) · [Релизы](https://github.com/DLAutyba/NexusPC/releases)

</div>

NexusPC использует **Telegram Bot API** как удалённый интерфейс для мониторинга и ограниченного управления собственным компьютером. Windows и Linux развиваются как отдельные реализации. Репозиторий хранит исходники, инженерную документацию, отчёты проверок и архив истории.

> **Текущее состояние на 1 декабря 2026 года:** Windows ZCode 1.7.0 — source pre-release; Linux 0.7.1 — Beta source. Protocol Kit 0.2.1 — черновик контракта, а не production Relay. Это не полностью проверенные стабильные бинарные релизы.

## Быстрая навигация

- **Публичный сайт:** <https://nexusypc.pages.dev/>
- **Windows 1.7.0:** [`platforms/windows/`](platforms/windows/) · [скачать исходники ZIP](https://github.com/DLAutyba/NexusPC/raw/refs/heads/main/website/archive/windows/releases/1.7.0/NexusPC_Windows_1.7.0_Source.zip)
- **Linux 0.7.1:** [`platforms/linux/`](platforms/linux/) · [скачать исходники ZIP](https://github.com/DLAutyba/NexusPC/raw/refs/heads/main/website/archive/linux/releases/0.7.1/NexusPC_Linux_0.7.1_Source.zip)
- **Linux Release Package:** [исходники + отчёт проверки + SHA-256](https://github.com/DLAutyba/NexusPC/raw/refs/heads/main/website/archive/linux/releases/0.7.1/NexusPC_Linux_0.7.1_Release_Package.zip)
- **Архитектура:** [`docs/architecture/OVERVIEW_RU.md`](docs/architecture/OVERVIEW_RU.md)
- **Текущий статус и проверки:** [`docs/STATUS_2026-12-01_RU.md`](docs/STATUS_2026-12-01_RU.md)
- **План релизов:** [`docs/RELEASE_PLAN_2026-12-01_RU.md`](docs/RELEASE_PLAN_2026-12-01_RU.md)
- **Реестр истории:** [`archive/ARCHIVE_REGISTRY_RU.md`](archive/ARCHIVE_REGISTRY_RU.md)
- **Политика безопасности:** [`SECURITY.md`](SECURITY.md)

## Что делает NexusPC

- Показывает выбранные параметры локальной системы: CPU, память, хранилище, uptime и состояние агента.
- Предоставляет ограниченный набор команд и уведомлений через Telegram Bot API.
- Привязывает установку к одному явно разрешённому приватному Telegram-аккаунту.
- Требует подтверждения потенциально опасных системных действий, например выключения или перезагрузки.
- Ограничивает удалённые действия allowlist-ом вместо произвольного выполнения команд.

NexusPC **не является удалённой shell-оболочкой**. Проект не использует Telegram Desktop `tdata`, MTProto user sessions, веб-камеру или микрофон.

## Состояние платформ

| Ветка | Версия | Статус | Проверки и ограничения |
|---|---:|---|---|
| Windows / ZCode | 1.7.0 | Source pre-release | Статические проверки: support report/metadata 12/12, extended regression 34/34, log rotation 5/5, monitoring/UI 18/18. Нативные MSVC/MinGW builds, установщик, GUI runtime, Windows 10/11 и live Telegram E2E ещё не подтверждены. |
| Linux | 0.7.1 | Beta source | CTest 2/2, CLI smoke и 130 статических/source checks прошли. Production libsecret, реальные GNOME Keyring/KDE Wallet D-Bus, Qt6 GUI runtime и live Telegram E2E требуют проверки. |
| Protocol Kit | 0.2.1 | Contract draft | JSON schemas и fixtures; транспорт не выбран. Production Relay и подключённых desktop-клиентов нет. |
| Claude GUI | 1.2.0 | Исторический эксперимент | Сохраняется отдельной экспериментальной веткой в архиве и не объединена с ZCode. |

Windows и Linux — отдельные кодовые базы, а не единый кроссплатформенный бинарник.

## Структура репозитория

```text
platforms/       Актуальные исходники Windows 1.7.0 и Linux 0.7.1
website/         Статический сайт и 50 ZIP-пакетов релизов/истории
website-src/     Исходники для генерации самодостаточного сайта
archive/         Реестр истории, происхождение архивов и контрольные суммы
docs/            Архитектура, статус, план релизов и инструкции публикации
scripts/         Генератор сайта и проверки репозитория
.github/         CI workflow, шаблоны issues и pull requests
```

Публикуемый сайт — `website/index.html`. Он генерируется из `website-src/` и содержит встроенные CSS, данные и JavaScript. ZIP-загрузки и отчёты находятся в `website/`.

## Проверки репозитория

```powershell
python scripts/build_website.py --check
python scripts/validate_repository.py
```

Проверки контролируют актуальность собранного сайта, локальные пути, ZIP CRC, SHA-256 и отдельные признаки утечки секретов. Они **не заменяют** нативную сборку, GUI/runtime на Windows или Linux, проверку установщика и live Telegram E2E.

Инструкции по платформам:

- Windows: [`platforms/windows/README_RU.md`](platforms/windows/README_RU.md)
- Linux: [`platforms/linux/README_RU.md`](platforms/linux/README_RU.md)

## Безопасность и публикация

- Не коммить Telegram Bot Tokens, реальные Telegram ID, личные логи, `config.json`, приватные ключи и скриншоты с персональными данными.
- Windows использует DPAPI для хранения токена текущего пользователя; DPAPI не защищает от вредоносного ПО с правами того же пользователя.
- Linux 0.7.1 использует freedesktop Secret Service через libsecret. Открытого plaintext fallback нет: при недоступном или заблокированном keyring операции с токеном завершаются ошибкой, а неудачная миграция сохраняет старый конфиг.
- До появления общего Relay не запускай несколько polling-агентов с одним Bot Token.
- Поддерживаются только явно разрешённые команды. Произвольное выполнение CMD, PowerShell или Bash не предоставляется.
- Исторический `NexusAPP.zip` и неклассифицированный `logs.zip` исключены из публичных загрузок.
- На сайте доступны 47 исторических пакетов и три актуальных Windows/Linux пакета; файлы проверяются по SHA-256.

Для Git-интеграции Cloudflare Pages используй отдельный проект: production branch `main`, build command пустой, output directory `website`. Существующий Direct Upload сайт следует сохранить до проверки новой Git-интеграции. Инструкция: [`docs/publishing/CLOUDFLARE_PAGES_GIT_SETUP_RU.md`](docs/publishing/CLOUDFLARE_PAGES_GIT_SETUP_RU.md).
