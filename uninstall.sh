#!/bin/sh
PREFIX="${1:-$HOME/.local}"
rm -f "$PREFIX/bin/explorer-fm" "$PREFIX/share/applications/explorer-fm.desktop" "$PREFIX/share/icons/hicolor/scalable/apps/explorer-fm.svg"
echo "Removed. Settings remain in ~/.config/explorer (delete manually if wanted)."
