#!/usr/bin/env python3
"""Build the self-contained static website from website-src inputs."""
from pathlib import Path
import argparse
import sys

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "website-src"
OUT = ROOT / "website" / "index.html"


def build() -> str:
    template = (SRC / "index.template.html").read_text(encoding="utf-8")
    css = (SRC / "styles.css").read_text(encoding="utf-8").strip()
    data = (SRC / "site-data.js").read_text(encoding="utf-8").strip()
    app = (SRC / "app.js").read_text(encoding="utf-8").strip()
    replacements = {
        "<!-- NEXUSPC_STYLES -->": f"<style>\n{css}\n</style>",
        "<!-- NEXUSPC_DATA -->": f"<script>\n{data}\n</script>",
        "<!-- NEXUSPC_APP -->": f"<script>\n{app}\n</script>",
    }
    result = template
    for marker, value in replacements.items():
        if result.count(marker) != 1:
            raise RuntimeError(f"Expected exactly one {marker} marker")
        result = result.replace(marker, value)
    if "<!-- NEXUSPC_" in result:
        raise RuntimeError("An unexpanded website build marker remains")
    return result


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true", help="fail if website/index.html is out of date")
    args = parser.parse_args()
    rendered = build()
    if args.check:
        if not OUT.exists() or OUT.read_text(encoding="utf-8") != rendered:
            print("website/index.html is out of date. Run: python scripts/build_website.py", file=sys.stderr)
            return 1
        print("Website bundle is up to date.")
        return 0
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(rendered, encoding="utf-8", newline="\n")
    print(f"Built {OUT.relative_to(ROOT)} ({OUT.stat().st_size:,} bytes)")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
