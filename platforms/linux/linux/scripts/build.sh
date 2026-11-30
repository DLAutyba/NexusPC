#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-linux}"
cmake -S "$ROOT/linux" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)}"
if [[ ! "$JOBS" =~ ^[0-9]+$ ]] || (( JOBS < 1 )); then JOBS=2; fi
if (( JOBS > 8 )); then JOBS=8; fi
cmake --build "$BUILD_DIR" --parallel "$JOBS"
ctest --test-dir "$BUILD_DIR" --output-on-failure
printf '\nBuild complete: %s/nexus-pc-control\n' "$BUILD_DIR"
if [[ -x "$BUILD_DIR/nexus-pc-control-gui" ]]; then
  printf 'GUI complete: %s/nexus-pc-control-gui\n' "$BUILD_DIR"
else
  printf 'Qt 6 Widgets unavailable: GUI target was skipped.\n'
fi
