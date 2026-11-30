#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-linux}"
bash "$ROOT/linux/scripts/build.sh"
GUI="$BUILD_DIR/nexus-pc-control-gui"
if [[ ! -x "$GUI" ]]; then
  echo "Qt6 Widgets не найдены или сборка GUI завершилась ошибкой. Установите qt6-base (CachyOS/Arch) либо qt6-base-dev (Debian/Ubuntu)." >&2
  exit 2
fi
exec "$GUI"
