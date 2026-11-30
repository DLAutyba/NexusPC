#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="${1:-$ROOT/build-linux/nexus-pc-control}"
[[ -x "$BIN" ]] || { echo "Missing executable: $BIN" >&2; exit 1; }
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
export HOME="$TMP/home"
unset XDG_CONFIG_HOME XDG_STATE_HOME
mkdir -p "$HOME"

"$BIN" --version | grep -q '0.5.0'
"$BIN" --help >/dev/null
printf '123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijk\n123456789\n30\n' | "$BIN" --configure >/dev/null
CONFIG="$HOME/.config/nexus-pc-control/config.json"
[[ -f "$CONFIG" ]]
[[ "$(stat -c '%a' "$CONFIG")" == "600" ]]
[[ "$(stat -c '%a' "$(dirname "$CONFIG")")" == "700" ]]
CHECK="$("$BIN" --check-config)"
grep -q 'Конфигурация: OK' <<<"$CHECK"
! grep -q '123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ' <<<"$CHECK"
grep -q 'Уведомления запуска/выключения:' <<<"$CHECK"
grep -q 'Тревоги CPU/RAM:' <<<"$CHECK"
STATUS="$("$BIN" --status)"
grep -q 'Устройство:' <<<"$STATUS"
grep -q 'ОЗУ:' <<<"$STATUS"
grep -q 'Корневой раздел' <<<"$STATUS"
PROCESSES=$("$BIN" --processes)
grep -q 'Топ процессов по ЦП' <<<"$PROCESSES"
echo 'PASS: CLI, config creation, file permissions, token redaction, system and process metrics.'
