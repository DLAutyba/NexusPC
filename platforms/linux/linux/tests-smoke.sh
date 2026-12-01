#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="${1:-$ROOT/build-linux/nexus-pc-control}"
[[ -x "$BIN" ]] || { echo "Missing executable: $BIN" >&2; exit 1; }
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
export HOME="$TMP/home"
export XDG_CONFIG_HOME="$TMP/config"
export XDG_STATE_HOME="$TMP/state"
export DBUS_SESSION_BUS_ADDRESS="unix:path=$TMP/nonexistent-dbus-session"
unset XDG_RUNTIME_DIR
mkdir -p "$HOME" "$XDG_CONFIG_HOME/nexus-pc-control"
chmod 700 "$XDG_CONFIG_HOME" "$XDG_CONFIG_HOME/nexus-pc-control"

"$BIN" --version | grep -q '0.7.1'
"$BIN" --help | grep -q -- "--doctor"

# Legacy 0.7.0 config must remain intact when Secret Service is unavailable.
CONFIG="$XDG_CONFIG_HOME/nexus-pc-control/config.json"
FAKE_TOKEN='123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijk'
printf '{"token":"%s","authorizedUserId":123456789,"shutdownCountdownSec":30}
' "$FAKE_TOKEN" > "$CONFIG"
chmod 600 "$CONFIG"
BEFORE="$(sha256sum "$CONFIG" | cut -d' ' -f1)"
if "$BIN" --check-config >"$TMP/check.out" 2>&1; then
  echo "Unexpectedly accessed Secret Service in isolated smoke environment" >&2
  exit 1
fi
grep -Eqi 'Secret Service|libsecret' "$TMP/check.out"
AFTER="$(sha256sum "$CONFIG" | cut -d' ' -f1)"
[[ "$BEFORE" == "$AFTER" ]]
! grep -q '"secretStorage"' "$CONFIG"

set +e
DOCTOR="$($BIN --doctor 2>&1)"
DOCTOR_RC=$?
set -e
[[ "$DOCTOR_RC" -eq 1 ]]
grep -q 'старый токен' <<<"$DOCTOR"
! grep -q "$FAKE_TOKEN" <<<"$DOCTOR"

STATUS="$("$BIN" --status)"
grep -q 'Устройство:' <<<"$STATUS"
grep -q 'ОЗУ:' <<<"$STATUS"
grep -q 'Корневой раздел' <<<"$STATUS"
PROCESSES="$("$BIN" --processes)"
grep -q 'Топ процессов по ЦП' <<<"$PROCESSES"

echo 'PASS: CLI local commands, keyring-required token access, safe legacy migration failure and doctor redaction.'
