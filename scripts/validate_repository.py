#!/usr/bin/env python3
"""Structural validation for the NexusPC monorepo and bundled website."""
from pathlib import Path
import hashlib
import json
import re
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "website"


def fail(message):
    print(f"FAIL: {message}")
    return False


def main():
    ok = True
    index = WEB / "index.html"
    if not index.exists():
        return 1 if fail("website/index.html missing") is False else 1
    html = index.read_text(encoding="utf-8")
    if "NexusPC" not in html or "NEXUSPC_DATA" not in html:
        ok &= fail("website index does not contain expected title/data")

    marker = "window.NEXUSPC_DATA = "
    pos = html.find(marker)
    if pos < 0:
        ok &= fail("NEXUSPC_DATA block not found")
        data = {}
    else:
        end = html.find(";", pos + len(marker))
        # JSON string fields do not contain raw semicolons in this data set.
        try:
            data = json.loads(html[pos + len(marker):end].strip())
        except Exception as exc:
            ok &= fail(f"website data JSON invalid: {exc}")
            data = {}

    if any(term in html.lower() for term in ["github-modal", "open-github-settings", "настроить github", "add link"]):
        ok &= fail("visitor-facing GitHub configuration UI must not be present")

    github = data.get("github", {})
    if github.get("repoRoot") != "https://github.com/DLAutyba/NexusPC":
        ok &= fail("default GitHub repository URL is not configured")

    records = data.get("archive", [])
    included = [r for r in records if r.get("included")]
    quarantined = [r for r in records if not r.get("included")]
    # Preserve the 47 historical public entries while allowing new release packages
    # to be added to the same downloadable catalog over time.
    if len(included) < 47 or len(quarantined) != 0:
        ok &= fail(f"expected at least 47 public downloadable records and no quarantine entries, got {len(included)} + {len(quarantined)}")

    seen_hashes = set()
    for r in included:
        p = r.get("localPath", "")
        file_path = WEB / p
        if not p or not file_path.is_file():
            ok &= fail(f"missing local archive: {p}")
            continue
        h = hashlib.sha256(file_path.read_bytes()).hexdigest()
        if h != r.get("sha256"):
            ok &= fail(f"SHA-256 mismatch: {p}")
        if h in seen_hashes:
            ok &= fail(f"duplicate downloadable payload hash: {p}")
        seen_hashes.add(h)
        if not r.get("repoPath", "").startswith("website/"):
            ok &= fail(f"repoPath must include website/ prefix: {r.get('repoPath')}")
        try:
            with zipfile.ZipFile(file_path) as zf:
                bad = zf.testzip()
                if bad:
                    ok &= fail(f"ZIP CRC failed: {p} -> {bad}")
        except Exception as exc:
            ok &= fail(f"invalid ZIP {p}: {exc}")

    if (WEB / "archive" / "NexusAPP.zip").exists():
        ok &= fail("quarantined NexusAPP.zip must not be in public website")
    if (WEB / "archive" / "logs.zip").exists():
        ok &= fail("unclassified logs.zip must not be in public website")

    for required in [
        ROOT / "platforms/windows/nexus-pc-control/CMakeLists.txt",
        ROOT / "platforms/linux/linux/CMakeLists.txt",
        ROOT / "README.md", ROOT / "README_RU.md", ROOT / "LICENSE",
        ROOT / "CONTRIBUTING.md", ROOT / "SECURITY.md",
        ROOT / "PUBLISH_TO_GITHUB.ps1", ROOT / "scripts/build_website.py",
    ]:
        if not required.exists():
            ok &= fail(f"required file missing: {required.relative_to(ROOT)}")

    # Local website paths used for downloadable files and report links must resolve.
    for href in re.findall(r'href=["\']([^"\']+)["\']', html, re.I):
        if href.startswith(("https://", "http://", "mailto:", "#", "data:", "javascript:")):
            continue
        local = href.split("#", 1)[0].split("?", 1)[0]
        if not local:
            continue
        if local.startswith(("archive/", "docs/", "assets/")) and not (WEB / local).exists():
            ok &= fail(f"broken local link in website: {href}")

    # Scan ordinary text/code files for obvious live Telegram tokens or private-key headers.
    token_re = re.compile(rb"\b[0-9]{6,12}:[A-Za-z0-9_-]{30,}\b")
    key_re = re.compile(rb"-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----")
    scan_roots = [ROOT / "platforms", ROOT / "website-src", ROOT / "scripts"]
    skip_suffixes = {".zip", ".ico", ".png", ".jpg", ".jpeg", ".svg"}
    for folder in scan_roots:
        for file in folder.rglob("*"):
            if not file.is_file() or file.suffix.lower() in skip_suffixes:
                continue
            # The validator necessarily contains the regex used to detect token patterns.
            if file.resolve() == Path(__file__).resolve():
                continue
            try:
                raw = file.read_bytes()
            except OSError:
                continue
            if token_re.search(raw):
                # This Linux smoke test deliberately feeds a clearly synthetic token
                # to verify configuration parsing; it is not a live credential.
                synthetic_fixture = (
                    file.name == "tests-smoke.sh"
                    and b"123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijk" in raw
                )
                if synthetic_fixture:
                    print(f"INFO: synthetic Telegram token fixture allowed: {file.relative_to(ROOT)}")
                else:
                    ok &= fail(f"possible Telegram bot token pattern in {file.relative_to(ROOT)}")
            if key_re.search(raw):
                ok &= fail(f"private key header found in {file.relative_to(ROOT)}")

    if ok:
        print(f"PASS: {len(included)} unique ZIP archives, ZIP CRC + SHA-256, website links, repo structure, and secret-pattern scan.")
        return 0
    return 1

if __name__ == "__main__":
    raise SystemExit(main())
