#!/usr/bin/env bash
set -euo pipefail
PREFIX="${PREFIX:-$HOME/.local}"
if command -v systemctl >/dev/null 2>&1 && systemctl --user show-environment >/dev/null 2>&1; then
  systemctl --user disable --now nexuspc-control.service 2>/dev/null || true
fi
rm -f "$HOME/.config/systemd/user/nexuspc-control.service"
if command -v systemctl >/dev/null 2>&1 && systemctl --user show-environment >/dev/null 2>&1; then
  systemctl --user daemon-reload || true
fi
rm -f "$PREFIX/bin/nexus-pc-control" "$PREFIX/bin/nexus-pc-control-gui"
rm -f "$PREFIX/share/applications/nexus-pc-control.desktop"
rm -f "$PREFIX/share/icons/hicolor/scalable/apps/nexus-pc-control.svg"
if command -v update-desktop-database >/dev/null 2>&1 && [[ -d "$PREFIX/share/applications" ]]; then
  update-desktop-database "$PREFIX/share/applications" >/dev/null 2>&1 || true
fi
echo "Удалены CLI, GUI, ярлык и служба. Документация и конфигурация в ~/.config/nexus-pc-control сохранены."
