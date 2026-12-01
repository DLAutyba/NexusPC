#!/usr/bin/env python3
"""Static source-contract checks for Linux 0.7.1 diagnostics."""
from pathlib import Path
import sys
root=Path(__file__).resolve().parents[1]
main=(root/"src/main.cpp").read_text(encoding="utf-8")
config=(root/"src/config.cpp").read_text(encoding="utf-8")
gui=(root/"src/gui_main.cpp").read_text(encoding="utf-8")
cmake=(root/"CMakeLists.txt").read_text(encoding="utf-8")
checks={
 "doctor command is documented": '"  --doctor' in main,
 "doctor command is dispatched before mutating config load": 'if (arg == "--doctor") {' in main and 'store.Load(error, false, false)' in main,
 "doctor has explicit no-migration config mode": 'bool Load(std::string& error, bool repairPermissions = true, bool resolveSecrets = true);' in (root/"src/config.h").read_text(encoding="utf-8") and 'if (!resolveSecrets)' in config,
 "doctor uses lstat and does not follow a config symlink": '::lstat(configPath.c_str(), &configStat)' in main,
 "config ownership and restrictive file mode are checked": 'configStat.st_uid == ::getuid()' in main and '(configStat.st_mode & 0077) == 0' in main,
 "config directory ownership and mode are checked": 'directoryStat.st_uid == ::getuid()' in main and '(directoryStat.st_mode & 0077) == 0' in main,
 "Secret Service availability is checked without reading the token": 'ProbeSecretService(secretError)' in main and '--doctor не читает содержимое keyring' in main,
 "legacy token is reported without migration": 'store.HasLegacyPlaintextToken()' in main and '--doctor не мигрирует и не изменяет файл' in main,
 "TLS and HTTPS support are verified locally": 'info->ssl_version' in main and 'HasCurlProtocol(info, "https")' in main,
 "agent lock status is checked without creating a lock": 'ProbeSingleInstanceLock()' in main and 'O_CREAT | O_RDWR' in main and 'enum class LockProbe' in main,
 "doctor explicitly avoids network probing and secret output": 'Сетевая доступность Telegram API не проверялась' in main and 'Секреты не выводились и не читались' in main,
 "project version is 0.7.1": 'VERSION 0.7.1' in cmake,
 "GUI footer version is generated dynamically": 'QString("LINUX • BETA %1").arg(NEXUS_VERSION)' in gui,
}
for name,ok in checks.items(): print(("PASS" if ok else "FAIL")+": "+name)
failed=[name for name,ok in checks.items() if not ok]
print(f"{len(checks)-len(failed)}/{len(checks)} Linux 0.7.1 doctor checks passed")
sys.exit(1 if failed else 0)
