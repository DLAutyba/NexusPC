# NexusPC Linux 0.4.2 Beta — отчёт изменений и проверок

## Что изменено
- `/start` показывает компактное меню из пяти пунктов/разделов.
- Диагностика: ресурсы, процессы, устройство, диски, сеть и скриншот.
- Управление: блокировка, выключение, перезагрузка и отмена.
- Уведомления: CPU/RAM и Online/Offline.
- Помощь показывает список текстовых команд.
- Вложенная навигация редактирует исходное сообщение. Если сообщение нельзя редактировать, отправляется новое меню; ответ `message is not modified` не создаёт дубликат.
- Меню использует существующие обработчики команд, сохраняя авторизацию, nonce-подтверждение выключения/перезагрузки и отмену.
- CHANGELOG, README, quick start, release notes, smoke test и CI синхронизированы с 0.4.2.

## Проверки в текущем контейнере
- CLI clean build GCC 14.2: успешно.
- CLI clean build Clang 17: успешно; присутствуют пять предупреждений signed/unsigned в старом `json.cpp`, не введённых этим patch.
- CTest: **1/1** на GCC и Clang.
- CLI filesystem/config/token-redaction smoke test: пройден на обеих сборках.
- GUI source/systemd audit: **16/16**.
- Telegram menu audit: **11/11**.
- Security static audit: **18/18**.
- Shell syntax checks и YAML parse для CI workflow: пройдены.

## Не выполнено
- Qt6 Widgets отсутствует, поэтому Qt GUI не компилировался и не запускался.
- Не выполнялся живой Telegram Bot API E2E.
- Не проверены CachyOS, KDE Plasma, GNOME и реальные сессии X11/Wayland.
- Bot Token по-прежнему хранится в `config.json` с режимом `0600` в каталоге `0700`. Это права доступа файловой системы, не шифрование.

Статус: **Beta source release**. CLI Telegram/menu code собран; GUI, desktop integration и реальное поведение на CachyOS требуют проверки на целевой машине.
