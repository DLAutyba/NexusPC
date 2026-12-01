#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PREFIX="${PREFIX:-$HOME/.local}"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-linux-release}"

need_cmd() { command -v "$1" >/dev/null 2>&1; }
check_missing() {
  missing=()
  for cmd in cmake c++ pkg-config python3; do need_cmd "$cmd" || missing+=("$cmd"); done
  pkg-config --exists libcurl 2>/dev/null || missing+=("libcurl-dev")
  pkg-config --exists libsecret-1 2>/dev/null || missing+=("libsecret development files")
  pkg-config --exists Qt6Widgets 2>/dev/null || missing+=("Qt6 Widgets")
}
show_dependency_hint() {
  echo "Не найдены компоненты сборки: ${missing[*]}"
  if command -v pacman >/dev/null 2>&1; then
    echo "Для CachyOS / Arch: sudo pacman -S --needed base-devel cmake pkgconf curl libsecret qt6-base python"
  elif command -v apt-get >/dev/null 2>&1; then
    echo "Для Debian / Ubuntu: sudo apt-get install build-essential cmake pkg-config libcurl4-openssl-dev libsecret-1-dev qt6-base-dev python3"
  elif command -v dnf >/dev/null 2>&1; then
    echo "Для Fedora: sudo dnf install gcc-c++ cmake pkgconf-pkg-config libcurl-devel libsecret-devel qt6-qtbase-devel python3"
  else
    echo "Установи CMake, C++ compiler, pkg-config, Python 3, libcurl, libsecret development files и Qt 6 Widgets."
  fi
}
install_dependencies() {
  if ! need_cmd sudo; then
    echo "Команда sudo не найдена. Установи зависимости вручную и повтори запуск." >&2
    return 1
  fi
  if command -v pacman >/dev/null 2>&1; then
    sudo pacman -S --needed base-devel cmake pkgconf curl libsecret qt6-base python
  elif command -v apt-get >/dev/null 2>&1; then
    sudo apt-get install build-essential cmake pkg-config libcurl4-openssl-dev libsecret-1-dev qt6-base-dev python3
  elif command -v dnf >/dev/null 2>&1; then
    sudo dnf install gcc-c++ cmake pkgconf-pkg-config libcurl-devel libsecret-devel qt6-qtbase-devel python3
  else
    echo "Автоматическая установка зависимостей для этого дистрибутива не настроена." >&2
    return 1
  fi
}

check_missing
if ((${#missing[@]})); then
  show_dependency_hint
  if [[ -t 0 ]]; then
    echo
    read -r -p "Попробовать установить зависимости через системный пакетный менеджер? [y/N] " answer
    case "${answer,,}" in
      y|yes|д|да)
        install_dependencies
        check_missing
        if ((${#missing[@]})); then
          echo "После установки всё ещё отсутствуют: ${missing[*]}" >&2
          show_dependency_hint
          exit 2
        fi
        ;;
      *)
        echo "Установка NexusPC отменена до изменения системы."
        exit 2
        ;;
    esac
  else
    echo "Повтори запуск в обычном терминале, чтобы разрешить установку зависимостей, или установи их вручную."
    exit 2
  fi
fi

printf '\n==> Сборка CLI и Qt6 GUI\n'
cmake -S "$ROOT/linux" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" -DCMAKE_INSTALL_DOCDIR=share/doc/nexus-pc-control -DNEXUS_REQUIRE_LIBSECRET=ON
cmake --build "$BUILD_DIR" --parallel "$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)"
ctest --test-dir "$BUILD_DIR" --output-on-failure
if [[ ! -x "$BUILD_DIR/nexus-pc-control-gui" ]]; then
  echo "Qt6 GUI target не создан. Установка отменена, частичная установка не выполнялась." >&2
  exit 3
fi

printf '\n==> Установка в %s\n' "$PREFIX"
cmake --install "$BUILD_DIR" --prefix "$PREFIX"
UNIT_DIR="$HOME/.config/systemd/user"
mkdir -p "$UNIT_DIR"
chmod 700 "$UNIT_DIR"
python3 - "$ROOT/linux/systemd/nexuspc-control.service.in" "$UNIT_DIR/nexuspc-control.service" "$PREFIX/bin/nexus-pc-control" <<'PY_UNIT'
from pathlib import Path
import sys
source = Path(sys.argv[1])
destination = Path(sys.argv[2])
executable = sys.argv[3]

def systemd_double_quote(value: str) -> str:
    # ExecStart is already double-quoted in the template. Escape systemd
    # quoting, environment expansion, and specifier characters in the path.
    return (value.replace('\\', '\\\\')
                 .replace('"', '\\"')
                 .replace('%', '%%')
                 .replace('$', '$$'))

text = source.read_text(encoding='utf-8').replace('@EXECUTABLE@', systemd_double_quote(executable))
destination.parent.mkdir(parents=True, exist_ok=True)
destination.write_text(text, encoding='utf-8')
destination.chmod(0o600)
PY_UNIT

DESKTOP_FILE="$PREFIX/share/applications/nexus-pc-control.desktop"
if [[ -f "$DESKTOP_FILE" ]]; then
  python3 - "$DESKTOP_FILE" "$PREFIX/bin/nexus-pc-control-gui" <<'PY_DESKTOP'
from pathlib import Path
import sys
file = Path(sys.argv[1])
executable = sys.argv[2]

def desktop_exec_quote(value: str) -> str:
    # Desktop Entry Exec is not a shell command. Quote one executable path
    # and escape characters reserved by the Desktop Entry command syntax.
    value = value.replace('%', '%%')
    for char in ('\\', '"', '`', '$'):
        value = value.replace(char, '\\' + char)
    return '"' + value + '"'

lines = file.read_text(encoding='utf-8').splitlines()
found = False
for index, line in enumerate(lines):
    if line.startswith('Exec='):
        lines[index] = 'Exec=' + desktop_exec_quote(executable)
        found = True
        break
if not found:
    raise SystemExit('Desktop launcher has no Exec= entry')
file.write_text('\n'.join(lines) + '\n', encoding='utf-8')
PY_DESKTOP
fi
if command -v systemctl >/dev/null 2>&1 && systemctl --user show-environment >/dev/null 2>&1; then
  systemctl --user daemon-reload
  echo "Установка завершена. Служба systemd установлена, но НЕ включена и НЕ запущена автоматически."
  echo "Открой приложение из меню или запусти: $PREFIX/bin/nexus-pc-control-gui"
else
  echo "Установка завершена. Сессия systemd --user не обнаружена; GUI может запускать CLI напрямую."
  echo "Запуск GUI: $PREFIX/bin/nexus-pc-control-gui"
fi
echo "Документация: $PREFIX/share/doc/nexus-pc-control/README_RU.md"
echo "CHANGELOG: $PREFIX/share/doc/nexus-pc-control/CHANGELOG.md"
