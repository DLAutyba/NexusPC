#!/usr/bin/env python3
from pathlib import Path
import sys
root = Path(__file__).resolve().parents[1] / 'src'
telegram = (root / 'telegram.cpp').read_text(encoding='utf-8')
config = (root / 'config.cpp').read_text(encoding='utf-8')
main = (root / 'main.cpp').read_text(encoding='utf-8')
checks = {
    'TLS peer verification': 'CURLOPT_SSL_VERIFYPEER, 1L' in telegram,
    'TLS hostname verification': 'CURLOPT_SSL_VERIFYHOST, 2L' in telegram,
    'HTTPS-only protocol': 'CURLOPT_PROTOCOLS_STR, "https"' in telegram or 'CURLPROTO_HTTPS' in telegram,
    'redirects disabled': 'CURLOPT_FOLLOWLOCATION, 0L' in telegram,
    'ambient proxy disabled': telegram.count('CURLOPT_PROXY, ""') >= 2,
    'curl verbose logging absent': 'CURLOPT_VERBOSE' not in telegram,
    'cookie jar/file absent': 'CURLOPT_COOKIEJAR' not in telegram and 'CURLOPT_COOKIEFILE' not in telegram,
    'Telegram session / MTProto storage absent': not any(x in telegram.lower() for x in ('tdata', 'mtproto', '.session', 'auth_key')),
    'config owner checked': 'st.st_uid != ::getuid()' in config,
    'config restrictive permissions': '0600' in config and '0700' in config,
    'token not printed by CLI': '<< cfg.token' not in main and '<< config_.token' not in main,
    'no curl URL logging': 'CURLINFO_EFFECTIVE_URL' not in telegram,
    'startup bootstrap retries transient network/API failures': 'retrying in ' in telegram and 'requestBootstrap("getMe"' in telegram and 'requestBootstrap("getWebhookInfo"' in telegram,
    'startup retry uses bounded exponential backoff': 'std::min(retrySeconds * 2, 30)' in telegram,
    'startup retry wait is interruptible by stop signal': 'while (!stopFlag_.load() && std::chrono::steady_clock::now() < deadline)' in telegram,
    'invalid-token class errors are not retried forever': 'isPermanentBootstrapError' in telegram and 'response.status == 401' in telegram,
    'failed Online notice retries at most every 30 seconds': 'now - lastStartupNotificationAttempt < std::chrono::seconds(30)' in telegram,
    'one user private-chat auth': 'chatId != config_.authorizedUserId' in telegram and 'chat->GetString("type") != "private"' in telegram,
}
for label, ok in checks.items():
    print(('PASS' if ok else 'FAIL') + '  ' + label)
if not all(checks.values()): sys.exit(1)
print(f'All {len(checks)} static security checks passed. This is not a penetration test.')
