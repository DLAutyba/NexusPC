#!/usr/bin/env python3
"""Run --doctor in isolated homes; verify read-only behavior and redaction."""
from pathlib import Path
import json, os, stat, subprocess, sys, tempfile
if len(sys.argv) != 2: raise SystemExit("usage: doctor_smoke.py /path/to/nexus-pc-control")
binary=str(Path(sys.argv[1]).resolve())

def env_for(home, cfg_home, state):
    env=os.environ.copy()
    env.update({"HOME":str(home), "XDG_CONFIG_HOME":str(cfg_home), "XDG_STATE_HOME":str(state),
                "DBUS_SESSION_BUS_ADDRESS":"unix:path=/nonexistent/nexuspc-test-bus"})
    env.pop("XDG_RUNTIME_DIR",None)
    return env

with tempfile.TemporaryDirectory(prefix="nexuspc-doctor-") as temp:
    root=Path(temp)
    # Missing config: --doctor must report the problem without creating folders/files.
    home=root/"home-missing"; cfg_home=root/"config-missing"; state=root/"state-missing"
    result=subprocess.run([binary,"--doctor"],capture_output=True,text=True,
                          env=env_for(home,cfg_home,state),timeout=10)
    output=result.stdout+result.stderr
    assert result.returncode == 1, output
    assert "[FAIL] Конфигурация" in output, output
    assert not cfg_home.exists(), "--doctor created the config directory"
    assert not state.exists(), "--doctor created the state directory"

    # Existing legacy config: doctor reports migration pending but never opens,
    # migrates, prints, chmods or deletes the old plaintext token.
    home=root/"home"; cfg_home=root/"config"; state=root/"state"
    confdir=cfg_home/"nexus-pc-control"; confdir.mkdir(parents=True, mode=0o700)
    conf=confdir/"config.json"
    fake_token="123456789:TEST_TOKEN_MUST_NEVER_APPEAR"
    conf.write_text(json.dumps({"token":fake_token,"authorizedUserId":987654321,"shutdownCountdownSec":30}),encoding="utf-8")
    conf.chmod(0o600); confdir.chmod(0o700); cfg_home.chmod(0o700)
    before=conf.read_bytes()
    result=subprocess.run([binary,"--doctor"],capture_output=True,text=True,
                          env=env_for(home,cfg_home,state),timeout=10)
    output=result.stdout+result.stderr
    assert result.returncode == 1, output
    assert "HTTPS" in output and "TLS" in output, output
    assert "Secret Service" in output and "старый токен" in output, output
    assert "Single-instance lock" in output, output
    assert fake_token not in output and "987654321" not in output, "doctor leaked a secret or Telegram ID"
    assert conf.read_bytes() == before, "--doctor modified/migrated legacy config"
    assert stat.S_IMODE(conf.stat().st_mode) == 0o600
    assert stat.S_IMODE(confdir.stat().st_mode) == 0o700
    assert not state.exists(), "--doctor created an agent state directory"

    # Unsafe modes must be reported without silent chmod side effects.
    conf.chmod(0o644)
    result=subprocess.run([binary,"--doctor"],capture_output=True,text=True,
                          env=env_for(home,cfg_home,state),timeout=10)
    output=result.stdout+result.stderr
    assert result.returncode == 1, output
    assert "[FAIL] Конфигурация" in output, output
    assert stat.S_IMODE(conf.stat().st_mode) == 0o644, "--doctor silently repaired file permissions"
    assert fake_token not in output and "987654321" not in output, "doctor leaked a secret or Telegram ID"
    print("PASS: --doctor is non-mutating, checks Secret Service/TLS/modes, and redacts token and Telegram ID")
