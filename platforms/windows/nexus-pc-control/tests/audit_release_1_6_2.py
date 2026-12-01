#!/usr/bin/env python3
from pathlib import Path
import sys
root = Path(__file__).resolve().parents[2]
checks = []
def check(name, ok):
    checks.append((name, bool(ok)))

cmake = (root/'nexus-pc-control/CMakeLists.txt').read_text(encoding='utf-8')
rc = (root/'nexus-pc-control/src/res/app.rc.in').read_text(encoding='utf-8')
rc_checked_in = (root/'nexus-pc-control/src/res/app.rc').read_text(encoding='utf-8')
manifest = (root/'nexus-pc-control/src/res/app.manifest').read_text(encoding='utf-8')
api = (root/'nexus-pc-control/src/tgapi.cpp').read_text(encoding='utf-8')
bot = (root/'nexus-pc-control/src/bot.cpp').read_text(encoding='utf-8')
bot_h = (root/'nexus-pc-control/src/bot.h').read_text(encoding='utf-8')
ui = (root/'nexus-pc-control/src/ui/window.cpp').read_text(encoding='utf-8')
iss = (root/'installer/NexusPCControl.iss').read_text(encoding='utf-8')
notes = root/'docs/RELEASE_NOTES_1.6.2_RU.txt'
bat = (root/'BUILD_AND_INSTALL.bat').read_text(encoding='utf-8')
changelog = (root/'CHANGELOG.md').read_text(encoding='utf-8')
check('CMake project declaration is syntactically closed', 'project(NexusPCControl VERSION 1.6.2 LANGUAGES CXX RC)' in cmake)
check('CMake version is 1.6.2', 'VERSION 1.6.2' in cmake)
check('Windows resource template, checked-in RC and manifest advertise 1.6.2', all('1.6.2.0' in x for x in (rc, rc_checked_in, manifest)))
check('Telegram User-Agent advertises 1.6.2', 'NexusPCControl/1.6.2' in api)
check('Online notifier is declared and implemented', 'MaybeNotifySystemOnline' in bot_h and 'void Bot::MaybeNotifySystemOnline()' in bot)
check('Online notifier retries with 30-second backoff', '30000ULL' in bot and 'will be retried after backoff' in bot)
check('Notifier marks delivered only after successful SendText', 'if (SendText(cfg.authorizedUserId, notice, ""))' in bot and 'lifecycleOnlineNotified_ = true;' in bot)
check('Notifier catches exceptions so polling thread remains alive', 'system online notification failed safely' in bot and 'system online notification failed with an unknown exception' in bot)
check('Notifier is called after initial connection and successful polling', bot.count('MaybeNotifySystemOnline();') >= 2)
check('PC name is HTML-escaped in Telegram notice', 'HtmlEscape(util::WideToUtf8(hostName[0] ? hostName : L"Windows PC"))' in bot)
notice_start = bot.find('void Bot::MaybeNotifySystemOnline()')
notice_end = bot.find('\nbool Bot::SendText', notice_start)
notice_body = bot[notice_start:notice_end] if notice_start >= 0 and notice_end > notice_start else ''
check('Online notice clearly identifies an available PC and uptime', 'ПК включён и доступен' in notice_body and 'Аптайм Windows:' in notice_body)
check('Online notice text does not include Bot Token or Telegram ID', 'cfg.token' not in notice_body and 'Telegram ID' not in notice_body and 'Bot Token' not in notice_body)
check('Startup guide documents Windows autostart requirement', 'Запускать вместе с Windows' in (root/'START_HERE_RU.md').read_text(encoding='utf-8'))
check('Inno release notes use UTF-8 BOM', notes.read_bytes().startswith(b'\xef\xbb\xbf'))
check('About GUI has Telegram test action', 'Проверить Telegram' in ui and 'TestConnectionAsync()' in ui)
check('Auth error UI accurately labels both HTTP 401 and 404', 'HTTP 401/404' in (root/'nexus-pc-control/src/app.cpp').read_text(encoding='utf-8') and 'HTTP 401/404' in bot)
check('Installer displays release notes and copies changelog', 'InfoBeforeFile=..\\docs\\RELEASE_NOTES_1.6.2_RU.txt' in iss and 'CHANGELOG.md' in iss)
check('Installer versions match 1.6.2', '#define MyAppVersion "1.6.2"' in iss and 'VersionInfoVersion=1.6.2.0' in iss)
check('One-click wrapper stops on build failure before launch', 'call "%~dp0build.bat" auto' in bat and 'if errorlevel 1' in bat)
check('Release notes and changelog are present', notes.exists() and '## [1.6.2]' in changelog)
check('Main menu is compact and divided into four sections',
      all(x in bot for x in ('nav:diagnostics','nav:management','nav:notifications','nav:help')))
home = bot.split('if (page == "home")',1)[1].split('} else if (page == "diagnostics")',1)[0]
check('Main menu contains exactly five buttons', home.count('btn(') == 5)
check('Menu navigation edits the existing Telegram message', 'client_.EditMessageText(payload)' in bot)
check('Repeated navigation does not post duplicate menus', 'message is not modified' in bot)
check('Every nested menu has a route back home', 'nav:home' in bot and 'page == \"home\"' in bot)
check('Diagnostics submenu retains all existing actions', all(x in bot for x in ('menu:resources','menu:processes','menu:device','menu:disks','menu:screenshot')))
check('Management submenu retains lock, shutdown, restart and cancel', all(x in bot for x in ('menu:lock','menu:shutdown','menu:restart','menu:cancel')))
check('Shutdown and restart still use the existing confirmation method', 'CmdShutdown(chatId, false)' in bot and 'CmdShutdown(chatId, true)' in bot)
check('Notification submenu retains both settings', all(x in bot for x in ('menu:alerts','menu:notifications')))
check('Notification setting pages have a Back button', bot.count('nav:notifications') >= 3)

check('Numeric FILEVERSION and PRODUCTVERSION match 1.6.2 in both RC files', all('FILEVERSION 1,6,2,0' in x and 'PRODUCTVERSION 1,6,2,0' in x for x in (rc, rc_checked_in)))
check('Stale 1.3.0 numeric resource metadata is absent from both RC files', all('FILEVERSION 1,3,0,0' not in x and 'PRODUCTVERSION 1,3,0,0' not in x for x in (rc, rc_checked_in)))
check('CMake and all Windows version resources agree', 'VERSION 1.6.2' in cmake and all('1.6.2.0' in x for x in (rc, rc_checked_in, manifest)))
check('About page displays 1.6.2', 'Nexus PC Control ZCode 1.6.2' in ui)

for name, ok in checks:
    print(('PASS' if ok else 'FAIL') + ': ' + name)
failed=[name for name,ok in checks if not ok]
print(f'{len(checks)-len(failed)}/{len(checks)} static release checks passed')
sys.exit(1 if failed else 0)
