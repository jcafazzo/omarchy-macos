#!/usr/bin/env bash
# omarchy-macos uninstaller: removes the managed config blocks and installed
# files, restores the previous icon theme. Leaves backups in place.
set -euo pipefail

STATE="$HOME/.local/share/omarchy-macos"
HYPR="$HOME/.config/hypr"
BIN="$HOME/.local/bin"
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
KEEP_WEBAPPS=0; NO_RELOAD=0
for a in "$@"; do
  case "$a" in
    --keep-webapps) KEEP_WEBAPPS=1 ;;
    --no-reload) NO_RELOAD=1 ;;
    *) echo "Unknown option: $a" >&2; exit 2 ;;
  esac
done
say() { printf '==> %s\n' "$*"; }

strip_block() {
  local f="$1" n="$2"
  [[ -f "$f" ]] || return 0
  sed -i "/^-- BEGIN omarchy-macos $n/,/^-- END omarchy-macos $n/d" "$f"
  sed -i -e :a -e '/^\n*$/{$d;N;ba' -e '}' "$f"
}

say "Removing macOS shortcut blocks"
strip_block "$HYPR/bindings.lua" bindings
strip_block "$HYPR/windows.lua" windows
strip_block "$HYPR/input.lua" trackpad

say "Removing switcher and helper scripts"
rm -f "$BIN/macos-window-switcher" "$BIN/mac-cycle-same-app" "$BIN/mac-force-quit"
rm -rf "$HOME/.local/share/macos-window-switcher"
rm -f "${XDG_CACHE_HOME:-$HOME/.cache}/macos-window-switcher-icons.tsv"
rm -f "${XDG_RUNTIME_DIR:-/run/user/$(id -u)}/macos-window-switcher.sock"

if [[ -d "$HOME/.local/share/icons/WhiteSur-Mac" || -f "$HOME/.config/omarchy/hooks/theme-set.d/30-macos-icon-theme" ]]; then
  say "Restoring icon theme"
  [[ -x "$REPO/icons/setup-icons.sh" ]] && "$REPO/icons/setup-icons.sh" --restore || true
  rm -f "$HOME/.config/omarchy/hooks/theme-set.d/30-macos-icon-theme"
  rm -rf "$HOME/.local/share/icons/WhiteSur-Mac"
fi

if (( ! KEEP_WEBAPPS )) && [[ -f "$STATE/webapps-installed.txt" ]]; then
  say "Removing web apps added by this pack"
  "$REPO/webapps/install-webapps.sh" --remove
fi
rm -f "$STATE/prev-gtk-icon-theme" "$STATE/prev-qt-icon-theme"

if (( ! NO_RELOAD )) && command -v hyprctl >/dev/null && [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
  hyprctl reload >/dev/null && say "Hyprland reloaded"
fi
say "Uninstalled. Backups remain in $STATE/backups/"
