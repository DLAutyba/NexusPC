#!/bin/bash
# Nexus PC Control - end-to-end test driver (local mock Telegram API)
# Tests: token validation (valid/invalid), pairing (dialog + code), auth denial,
#        all main commands, shutdown confirm/cancel (testMode), screenshot flow,
#        reconnection, 502 backoff recovery, group-traffic rejection.
set -u

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
BUILD_DIR="${NEXUS_BUILD_DIR:-$ROOT/build-test}"
APP="$BUILD_DIR/bin/NexusPCControl.exe"
MOCK="$BUILD_DIR/bin/mocktg.exe"
TESTS="$SCRIPT_DIR"
TD="$ROOT/testdata"
TEMP_DIR_RAW="${TEMP:-${TMPDIR:-/tmp}}"
TEMP_DIR="$TEMP_DIR_RAW"
if command -v cygpath >/dev/null 2>&1; then
    TEMP_DIR="$(cygpath -u "$TEMP_DIR_RAW")"
fi
APP_PID=""
MOCK_PID=""
mkdir -p "$TD"
RES_FILE="$TD/e2e_results.txt"
: > "$RES_FILE"

PASS=0; FAIL=0
pass() { PASS=$((PASS+1)); echo "PASS: $1" >> "$RES_FILE"; echo "PASS: $1"; }
fail() { FAIL=$((FAIL+1)); echo "FAIL: $1" >> "$RES_FILE"; echo "FAIL: $1"; }

kill_exact_pid() {
    local pid="$1"
    [ -n "$pid" ] || return 0
    if command -v taskkill >/dev/null 2>&1; then
        taskkill //PID "$pid" //T //F >/dev/null 2>&1 || true
    else
        kill "$pid" >/dev/null 2>&1 || true
    fi
}
kill_app()  { kill_exact_pid "$APP_PID"; APP_PID=""; sleep 1; }
kill_mock() { kill_exact_pid "$MOCK_PID"; MOCK_PID=""; sleep 1; }
to_native_path() {
    if command -v cygpath >/dev/null 2>&1; then cygpath -w "$1"; else printf '%s' "$1"; fi
}
start_app() { "$APP" >/dev/null 2>&1 & APP_PID=$!; }
start_mock() {
    local port="$1" data_dir="$2"
    local native_dir
    native_dir="$(to_native_path "$data_dir")"
    "$MOCK" "$port" "$native_dir" >/dev/null 2>&1 & MOCK_PID=$!
}
count_temp_shots() {
    find "$TEMP_DIR" -maxdepth 1 -type f -name 'nexus_shot_*' 2>/dev/null | wc -l | tr -d '[:space:]'
}

freshen_dates() {
    local now
    now="$(date +%s)"
    sed -E "s/\"date\":[0-9]+/\"date\":${now}/g"
}

write_update() { # $1 = dataDir, $2 = filename, $3 = json
    printf '%s\n' "$3" | freshen_dates > "$1/inbox/$2"
}

count_outbox() { grep -c "\"type\":\"$2\"" "$1/outbox.jsonl" 2>/dev/null || echo 0; }
has_outbox()   { grep -q "$2" "$1/outbox.jsonl" 2>/dev/null; }

############################################################
kill_app; kill_mock
if [ ! -f "$APP" ]; then
    fail "NexusPCControl.exe not found at $APP (run build-dev.bat first)"
    exit 1
fi
if [ ! -f "$MOCK" ]; then
    fail "mocktg.exe not found at $MOCK (run build-dev.bat first)"
    exit 1
fi

############################################################
echo "=== T1: invalid token -> AuthError ===" | tee -a "$RES_FILE"
CFG1="$TD/NexusPC_e2e_badtoken"
rm -rf "$CFG1"; mkdir -p "$CFG1/logs" "$CFG1/inbox"
cat > "$CFG1/config.json" <<EOF
{"apiBase":"http://127.0.0.1:8091","tokenEnc":"","authorizedUserId":0,"authorizedUserName":"","autostart":false,"startHidden":true,"firstRunDone":true,"shutdownCountdownSec":30,"testMode":true,"debugLog":true}
EOF
MOCKDATA1="$TD/mock_badtoken"; rm -rf "$MOCKDATA1"; mkdir -p "$MOCKDATA1/inbox"
start_mock 8091 "$MOCKDATA1"
sleep 1
export NEXUS_CONFIG_DIR="$(cygpath -w "$CFG1")"
"$APP" --exit-after-setup --token="WRONGTOKEN:badbot"
start_app
sleep 8
if grep -q "Токен отклонён Telegram (401)" "$CFG1/logs/app.log"; then
    pass "T1 invalid token rejected with AuthError"
else
    fail "T1 invalid token handling"
    grep -i "state\|401" "$CFG1/logs/app.log" | tail -5
fi
kill_app

############################################################
echo "=== T2: valid token -> connected + setMyCommands ===" | tee -a "$RES_FILE"
CFG2="$TD/NexusPC_e2e_main"
rm -rf "$CFG2"; mkdir -p "$CFG2/logs" "$CFG2/inbox"
cat > "$CFG2/config.json" <<EOF
{"apiBase":"http://127.0.0.1:8091","tokenEnc":"","authorizedUserId":0,"authorizedUserName":"","autostart":false,"startHidden":true,"firstRunDone":true,"shutdownCountdownSec":30,"testMode":true,"debugLog":true}
EOF
MOCKDATA="$TD/mock_main"; rm -rf "$MOCKDATA"; mkdir -p "$MOCKDATA/inbox"
kill_mock
start_mock 8091 "$MOCKDATA"
sleep 1
export NEXUS_CONFIG_DIR="$(cygpath -w "$CFG2")"
"$APP" --exit-after-setup --token="TEST123:mockbot"
start_app
sleep 8
if grep -q "setMyCommands: ok" "$CFG2/logs/app.log"; then
    pass "T2 token validated, commands registered"
else
    fail "T2 connection"
    tail -10 "$CFG2/logs/app.log"
fi
if has_outbox "$MOCKDATA" "setMyCommands"; then
    pass "T2b setMyCommands request seen by server"
else
    fail "T2b setMyCommands"
fi

############################################################
echo "=== T3: unauthorized user denied; /start triggers pair request ===" | tee -a "$RES_FILE"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(to_native_path "$TESTS/click_button.ps1")" -Title "запрос доступа" -Button "Да" -TimeoutSec 40 >/dev/null 2>&1 &
CLICKER=$!
write_update "$MOCKDATA" "001.json" '{"update_id":101,"message":{"message_id":1,"from":{"id":111,"is_bot":false,"first_name":"Тест","username":"test_user"},"chat":{"id":111,"type":"private"},"date":1700000001,"text":"/start"}}'
sleep 6
wait $CLICKER 2>/dev/null
sleep 3
if has_outbox "$MOCKDATA" "Доступ к компьютеру ещё не выдан"; then
    pass "T3 unauthorized /start gets pairing instructions"
else
    fail "T3 unauthorized /start handling"
fi
CFGPAIR=$(cat "$CFG2/config.json")
if echo "$CFGPAIR" | grep -q '"authorizedUserId":111'; then
    pass "T3b user 111 paired via desktop dialog"
else
    fail "T3b desktop pairing"
    cat "$CFG2/config.json"
fi
if has_outbox "$MOCKDATA" "Доступ разрешён"; then
    pass "T3c welcome message sent to paired user"
else
    fail "T3c welcome"
fi

############################################################
echo "=== T4: /status /resources /processes /help ===" | tee -a "$RES_FILE"
write_update "$MOCKDATA" "002.json" '{"update_id":102,"message":{"message_id":2,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000002,"text":"/status"}}'
sleep 4
write_update "$MOCKDATA" "003.json" '{"update_id":103,"message":{"message_id":3,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000003,"text":"/resources"}}'
sleep 4
write_update "$MOCKDATA" "004.json" '{"update_id":104,"message":{"message_id":4,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000004,"text":"/processes"}}'
sleep 5
write_update "$MOCKDATA" "005.json" '{"update_id":105,"message":{"message_id":5,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000005,"text":"/help"}}'
sleep 4
if has_outbox "$MOCKDATA" "Состояние компьютера" && has_outbox "$MOCKDATA" "ЦП"; then
    pass "T4 /status"
else fail "T4 /status"; fi
if has_outbox "$MOCKDATA" "Ресурсы компьютера" && has_outbox "$MOCKDATA" "Диск C:"; then
    pass "T4b /resources"
else fail "T4b /resources"; fi
if has_outbox "$MOCKDATA" "Топ процессов" && has_outbox "$MOCKDATA" "NexusPCControl"; then
    pass "T4c /processes lists real processes"
else fail "T4c /processes"; fi
if has_outbox "$MOCKDATA" "Доступные команды"; then
    pass "T4d /help"
else fail "T4d /help"; fi

############################################################
echo "=== T5: /screenshot captures visible desktop, sends photo, deletes temp ===" | tee -a "$RES_FILE"
BEFORE_SHOTS=$(count_temp_shots)
write_update "$MOCKDATA" "006.json" '{"update_id":106,"message":{"message_id":6,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000006,"text":"/screenshot"}}'
sleep 10
if has_outbox "$MOCKDATA" "sendPhoto"; then
    pass "T5 sendPhoto delivered"
else fail "T5 sendPhoto"; fi
if [ -f "$MOCKDATA/photo_1.bin" ]; then
    SZ=$(stat -c %s "$MOCKDATA/photo_1.bin")
    if [ "$SZ" -gt 20000 ]; then
        pass "T5b photo payload is a real image ($SZ bytes)"
    else fail "T5b photo too small ($SZ bytes)"; fi
else fail "T5b photo file missing"; fi
AFTER_SHOTS=$(count_temp_shots)
if [ "$AFTER_SHOTS" -le "$BEFORE_SHOTS" ]; then
    pass "T5c screenshot temp files were cleaned up"
else fail "T5c screenshot temp files increased: before=$BEFORE_SHOTS after=$AFTER_SHOTS"; fi

############################################################
echo "=== T6: /shutdown -> confirmation -> confirm (testMode) -> /cancel ===" | tee -a "$RES_FILE"
write_update "$MOCKDATA" "007.json" '{"update_id":107,"message":{"message_id":7,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000007,"text":"/shutdown"}}'
sleep 4
if has_outbox "$MOCKDATA" "Вы действительно хотите выключить"; then
    pass "T6 /shutdown asks confirmation"
else fail "T6 /shutdown confirm prompt"; fi
SHUTDOWN_CB=$(grep -oE 'confirm_yes:[a-f0-9]{16}' "$MOCKDATA/outbox.jsonl" 2>/dev/null | tail -n 1 || true)
if [ -n "$SHUTDOWN_CB" ]; then
    pass "T6b unique one-time inline confirmation generated"
else
    fail "T6b unique confirmation callback missing"
fi
# Simulate pressing the current inline "Yes" button using its actual nonce.
printf '{"update_id":108,"callback_query":{"id":"cbq1","from":{"id":111,"is_bot":false,"first_name":"Тест"},"message":{"message_id":700,"chat":{"id":111,"type":"private"},"date":1700000008},"data":"%s"}}\n' "$SHUTDOWN_CB" | freshen_dates > "$MOCKDATA/inbox/008.json"
sleep 4
if has_outbox "$MOCKDATA" "Тестовый режим"; then
    pass "T6c confirmation handled, testMode suppressed real shutdown"
else fail "T6c shutdown confirm"; fi
# Replaying the same callback must be rejected (single-use nonce).
printf '{"update_id":109,"callback_query":{"id":"cbq1-replay","from":{"id":111,"is_bot":false,"first_name":"Тест"},"message":{"message_id":700,"chat":{"id":111,"type":"private"},"date":1700000018},"data":"%s"}}\n' "$SHUTDOWN_CB" | freshen_dates > "$MOCKDATA/inbox/018.json"
sleep 4
if has_outbox "$MOCKDATA" "подтверждение устарело"; then
    pass "T6e replayed confirmation rejected"
else fail "T6e replayed confirmation was not rejected"; fi
write_update "$MOCKDATA" "009.json" '{"update_id":110,"message":{"message_id":9,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000009,"text":"/cancel"}}'
sleep 4
if has_outbox "$MOCKDATA" "Тестовый режим] Отмена"; then
    pass "T6d /cancel acknowledged"
else fail "T6d /cancel"; fi

# A fresh, not-yet-confirmed action must also be invalidated by /cancel.
write_update "$MOCKDATA" "019.json" '{"update_id":111,"message":{"message_id":19,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000019,"text":"/shutdown"}}'
sleep 4
PRE_CANCEL_CB=$(grep -oE 'confirm_yes:[a-f0-9]{16}' "$MOCKDATA/outbox.jsonl" 2>/dev/null | tail -n 1 || true)
if [ -n "$PRE_CANCEL_CB" ]; then
    write_update "$MOCKDATA" "020.json" '{"update_id":112,"message":{"message_id":20,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000020,"text":"/cancel"}}'
    sleep 4
    printf '{"update_id":113,"callback_query":{"id":"cbq-cancelled","from":{"id":111,"is_bot":false,"first_name":"Тест"},"message":{"message_id":720,"chat":{"id":111,"type":"private"},"date":1700000021},"data":"%s"}}\n' "$PRE_CANCEL_CB" | freshen_dates > "$MOCKDATA/inbox/021.json"
    sleep 4
    if has_outbox "$MOCKDATA" "Это подтверждение устарело или уже использовано"; then
        pass "T6f /cancel invalidates an unconfirmed shutdown button"
    else fail "T6f stale shutdown button remained usable after /cancel"; fi
else
    fail "T6f unconfirmed shutdown callback missing"
fi

############################################################
echo "=== T7: /restart confirm + /lock (testMode) ===" | tee -a "$RES_FILE"
write_update "$MOCKDATA" "010.json" '{"update_id":114,"message":{"message_id":10,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000010,"text":"/restart"}}'
sleep 4
RESTART_CB=$(grep -oE 'confirm_yes:[a-f0-9]{16}' "$MOCKDATA/outbox.jsonl" 2>/dev/null | tail -n 1 || true)
if [ -n "$RESTART_CB" ]; then
    printf '{"update_id":115,"callback_query":{"id":"cbq2","from":{"id":111,"is_bot":false,"first_name":"Тест"},"message":{"message_id":711,"chat":{"id":111,"type":"private"},"date":1700000011},"data":"%s"}}\n' "$RESTART_CB" | freshen_dates > "$MOCKDATA/inbox/011.json"
    sleep 4
    if has_outbox "$MOCKDATA" "было бы запущено"; then
        pass "T7 restart confirm handled in testMode"
    else fail "T7 restart confirm"; fi
else
    fail "T7 unique restart callback missing"
fi
write_update "$MOCKDATA" "012.json" '{"update_id":116,"message":{"message_id":12,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000012,"text":"/lock"}}'
sleep 4
if has_outbox "$MOCKDATA" "Команда блокировки получена"; then
    pass "T7b /lock handled in testMode"
else fail "T7b /lock"; fi

############################################################
echo "=== T8: second user denied while paired; group traffic ignored ===" | tee -a "$RES_FILE"
write_update "$MOCKDATA" "013.json" '{"update_id":117,"message":{"message_id":13,"from":{"id":999,"is_bot":false,"first_name":"Чужой"},"chat":{"id":999,"type":"private"},"date":1700000013,"text":"/status"}}'
sleep 4
if has_outbox "$MOCKDATA" "Доступ запрещён"; then
    pass "T8 unauthorized user rejected"
else fail "T8 unauthorized rejection"; fi
OUT_BEFORE=$(count_outbox "$MOCKDATA" "sendMessage")
write_update "$MOCKDATA" "014.json" '{"update_id":118,"message":{"message_id":14,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":-100123,"type":"group","title":"group"},"date":1700000014,"text":"/status"}}'
sleep 4
OUT_AFTER=$(count_outbox "$MOCKDATA" "sendMessage")
if [ "$OUT_BEFORE" -eq "$OUT_AFTER" ]; then
    pass "T8b group messages ignored completely"
else fail "T8b group message was answered"; fi

############################################################
echo "=== T9: 502 failure -> backoff -> recovery ===" | tee -a "$RES_FILE"
touch "$MOCKDATA/fail_next"
sleep 6
if grep -q "Ошибка Telegram API (HTTP 502)" "$CFG2/logs/app.log"; then
    pass "T9 502 handled with backoff"
else fail "T9 502 handling"; fi
sleep 8
# check it reconnected: a subsequent command should still work
write_update "$MOCKDATA" "015.json" '{"update_id":119,"message":{"message_id":15,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000015,"text":"/status"}}'
sleep 6
OUT_NOW=$(count_outbox "$MOCKDATA" "sendMessage")
if [ "$OUT_NOW" -gt 0 ] && has_outbox "$MOCKDATA" "Состояние компьютера"; then
    N_STATUS=$(grep -c "Состояние компьютера" "$MOCKDATA/outbox.jsonl")
    if [ "$N_STATUS" -ge 2 ]; then
        pass "T9b recovered after 502 and answered again"
    else fail "T9b recovery incomplete"; fi
else fail "T9b no answer after recovery"; fi

############################################################
echo "=== T10: app restart -> reconnects automatically ===" | tee -a "$RES_FILE"
kill_app
sleep 2
start_app
sleep 8
write_update "$MOCKDATA" "016.json" '{"update_id":120,"message":{"message_id":16,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000016,"text":"/status"}}'
sleep 6
if tail -30 "$MOCKDATA/outbox.jsonl" | grep -q "Состояние компьютера"; then
    pass "T10 reconnection after restart"
else fail "T10 reconnection"; fi

############################################################
echo "=== T11: reset pairing -> denied again ===" | tee -a "$RES_FILE"
kill_app; sleep 2
sed -i 's/"authorizedUserId":111/"authorizedUserId":0/; s/"authorizedUserName":"[^"]*"/"authorizedUserName":""/' "$CFG2/config.json"
start_app
sleep 8
write_update "$MOCKDATA" "017.json" '{"update_id":121,"message":{"message_id":17,"from":{"id":111,"is_bot":false,"first_name":"Тест"},"chat":{"id":111,"type":"private"},"date":1700000017,"text":"/status"}}'
sleep 4
if tail -10 "$MOCKDATA/outbox.jsonl" | grep -q "Доступ запрещён\|не выдан"; then
    pass "T11 revoked pairing rejects previous user"
else fail "T11 revoke"; fi

############################################################
echo "=== T12: pairing code attempts are rate limited ===" | tee -a "$RES_FILE"
# Pairing secrets are deliberately not logged. Exercise the fail-closed path
# with five invalid attempts and verify the lockout response.
for i in 1 2 3 4 5; do
    fname=$(printf '02%d.json' "$i")
    uid=$((121 + i))
    printf '{"update_id":%d,"message":{"message_id":%d,"from":{"id":222,"is_bot":false,"first_name":"Второй"},"chat":{"id":222,"type":"private"},"date":1700000020,"text":"/pair WRONGCODE"}}\n' "$uid" "$uid" | freshen_dates > "$MOCKDATA/inbox/$fname"
    sleep 2
done
if tail -30 "$MOCKDATA/outbox.jsonl" | grep -q "Слишком много неверных попыток"; then
    pass "T12 invalid pairing attempts trigger temporary lockout for one user"
else fail "T12 pairing rate limit"; fi
# A second Telegram user must still be able to attempt pairing. The first
# user's lockout must not become a global denial of service.
printf '{"update_id":127,"message":{"message_id":127,"from":{"id":333,"is_bot":false,"first_name":"Третий"},"chat":{"id":333,"type":"private"},"date":1700000030,"text":"/pair WRONGCODE"}}\n' | freshen_dates > "$MOCKDATA/inbox/030.json"
sleep 4
if tail -10 "$MOCKDATA/outbox.jsonl" | grep -q "Неверный или истёкший код сопряжения"; then
    pass "T12b another user is not blocked by the first user's lockout"
else fail "T12b pair lockout incorrectly affects another user"; fi

############################################################
kill_app; kill_mock
echo "================================" >> "$RES_FILE"
echo "TOTAL: PASS=$PASS FAIL=$FAIL" >> "$RES_FILE"
echo "TOTAL: PASS=$PASS FAIL=$FAIL"
if [ "$FAIL" -gt 0 ]; then exit 1; fi
exit 0
