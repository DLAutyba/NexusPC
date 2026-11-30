# NexusPC — как опубликовать стартовый репозиторий

Подготовленный комплект рассчитан на GitHub-аккаунт `DLAutyba` и репозиторий `NexusPC`.

## 1. Создать пустой репозиторий

Открой <https://github.com/new>.

- Owner: `DLAutyba`
- Repository name: `NexusPC`
- Visibility: Public
- Не добавляй README, `.gitignore` или License автоматически.

Нажми Create repository. Адрес должен быть `https://github.com/DLAutyba/NexusPC`.

## 2. Загрузить файлы с Windows

1. Распакуй `NexusPC_Repository_Initial.zip` в отдельную папку.
2. Установи Git for Windows: <https://git-scm.com/download/win>.
3. Запусти `PUBLISH_TO_GITHUB.bat` из корня распакованной папки.
4. Если Git Credential Manager попросит авторизацию, заверши её в браузере.
5. После сообщения об успешном push открой `https://github.com/DLAutyba/NexusPC`.

Скрипт не использует force-push. Если удалённый репозиторий уже содержит коммиты, он остановится или Git отклонит push. Не обходи это force-push без проверки истории.

## 3. Подключить Cloudflare Pages к GitHub

Не удаляй текущий сайт `https://nexusypc.pages.dev/`. Сначала создай отдельный Pages-проект через Git integration:

- Workers & Pages → Create application → Pages → Import an existing Git repository
- Repository: `DLAutyba/NexusPC`
- Production branch: `main`
- Root directory: `/`
- Build command: пусто
- Build output directory: `website`

Сохрани проект и дождись успешного deployment. Потом проверь главную, вкладки, поиск, фильтры, скачивание архивов и GitHub-ссылки. Старый Direct Upload-сайт оставь как резервный, пока новый сайт не проверен.

## 4. Обычные обновления

Изменяй исходники в `platforms/`, документацию или данные сайта. Затем выполни:

```powershell
python scripts/build_website.py
python scripts/validate_repository.py
```

Если проверки прошли, создай commit и push в `main`. Cloudflare Pages запустит deployment автоматически.

## Содержимое и ограничения

- 47 уникальных исторических ZIP-архивов включены в публичную выдачу сайта.
- `NexusAPP.zip` исключён: в нём обнаружены старый EXE, build/cache и тестовые данные.
- `logs.zip` исключён как неклассифицированный архив.
- Windows ZCode 1.6.1 — source pre-release, не проверенный Windows-бинарный релиз.
- Linux 0.5.0 — Beta source; Qt6 GUI и полный runtime не подтверждены.
- Никакие реальные Bot Token, `config.json`, персональные логи или реальные Telegram ID не должны попасть в публичный репозиторий.
