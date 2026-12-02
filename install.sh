#!/bin/sh
# Usage: ./install.sh [PREFIX]   (default: ~/.local, no root needed). Never touches the system file manager.
set -e
PREFIX="${1:-$HOME/.local}"; HERE="$(cd "$(dirname "$0")" && pwd)"
BIN="$HERE/build/explorer"; [ -x "$BIN" ] || BIN="$HERE/bin/explorer-fm"
[ -x "$BIN" ] || { echo "Build first: mkdir build && cd build && cmake .. && make"; exit 1; }
install -Dm755 "$BIN" "$PREFIX/bin/explorer-fm"
install -Dm644 "$HERE/packaging/explorer-fm.desktop" "$PREFIX/share/applications/explorer-fm.desktop"
install -Dm644 "$HERE/packaging/explorer-fm.svg" "$PREFIX/share/icons/hicolor/scalable/apps/explorer-fm.svg"
command -v update-desktop-database >/dev/null && update-desktop-database "$PREFIX/share/applications" 2>/dev/null || true
echo "Installed to $PREFIX. Run: explorer-fm"
