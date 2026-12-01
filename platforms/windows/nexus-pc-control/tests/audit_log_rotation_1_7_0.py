#!/usr/bin/env python3
"""Check that Windows logger rotation is enforced on every append."""
from pathlib import Path
import sys
src=(Path(__file__).resolve().parents[1]/"src/log.cpp").read_text(encoding="utf-8")
write=src[src.find("void Write("):src.find("void Debug(")]
checks={
 "per-write size check exists": "GetFileSizeEx(h, &currentSize)" in write,
 "size limit is checked before append": write.find("GetFileSizeEx(h, &currentSize)") < write.find("WriteFile(h, line"),
 "oversized file is moved to app.2.log": "app.2.log" in write and "MoveFileExW" in write,
 "new active log is reopened": write.count("CreateFileW(path.c_str()") >= 2,
 "one-shot rotation latch removed": "rotated.exchange" not in write and "atomic<bool> rotated" not in write,
}
for name,ok in checks.items(): print(("PASS" if ok else "FAIL")+": "+name)
failed=[name for name,ok in checks.items() if not ok]
print(f"{len(checks)-len(failed)}/{len(checks)} log rotation checks passed")
sys.exit(1 if failed else 0)
