# Публикация NexusPC в GitHub и Cloudflare Pages

## Репозиторий

Публичный репозиторий: <https://github.com/DLAutyba/NexusPC>. Посетителям сайта не предлагается менять адрес репозитория или ветку: все внешние ссылки ведут на официальный `main`.

## Cloudflare Pages Git integration

Создай отдельный Pages-проект и импортируй `DLAutyba/NexusPC` через Git integration. Существующий Direct Upload сайт не удаляй до проверки нового.

- Production branch: `main`
- Root directory: `/`
- Build command: пусто
- Build output directory: `website`

После подключения каждый push в `main` запускает новый deployment. Это настройка владельца проекта в панели Cloudflare, а не действие для посетителей сайта.

## Проверка перед релизом

```powershell
python scripts/build_website.py --check
python scripts/validate_repository.py
```

Проверяй главную, три вкладки, быстрые инструкции, поиск, фильтры, все 47 ZIP-ссылок и GitHub source links. Не публикуй Telegram Bot Token, конфигурации, реальные Telegram ID, пользовательские логи или скриншоты.

## Следующие обновления

Обновляй `platforms/`, `docs/`, `CHANGELOG.md`, `ROADMAP_RU.md` и при необходимости `website-src/`. Собери самодостаточную страницу и выполни проверки. После push в `main` Cloudflare Pages автоматически обновит публичный сайт. Исторические ZIP не перезаписывай.
