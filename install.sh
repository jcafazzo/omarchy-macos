#!/usr/bin/env bash
# omarchy-macos installer: macOS-like shortcuts, native Cmd+Tab switcher and
# full-color WhiteSur icons for any Omarchy Linux machine.
# Idempotent, backs up first, no background services, no reboot.
set -euo pipefail

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
STATE="$HOME/.local/share/omarchy-macos"
HYPR="$HOME/.config/hypr"
BIN="$HOME/.local/bin"
UIDIR="$HOME/.local/share/macos-window-switcher"

WITH_WEBAPPS=0; SKIP_ICONS=0; WITH_TRACKPAD=0; DO_UNINSTALL=0; FORCE=0; NO_RELOAD=0
for a in "$@"; do
  case "$a" in
    --with-webapps) WITH_WEBAPPS=1 ;;
    --skip-icons) SKIP_ICONS=1 ;;
    --with-trackpad) WITH_TRACKPAD=1 ;;
    --uninstall) DO_UNINSTALL=1 ;;
    --force) FORCE=1 ;;
    --no-reload) NO_RELOAD=1 ;;
    -h|--help)
      cat <<HELP
Usage: ./install.sh [--with-webapps] [--skip-icons] [--with-trackpad] [--force] [--no-reload]
       ./install.sh --uninstall      (same as ./uninstall.sh)
HELP
      exit 0 ;;
    *) echo "Unknown option: $a (see --help)" >&2; exit 2 ;;
  esac
done

if (( DO_UNINSTALL )); then exec "$REPO/uninstall.sh"; fi

say() { printf '==> %s\n' "$*"; }
die() { printf 'ERROR: %s\n' "$*" >&2; exit 1; }

[[ "$(uname -s)" == Linux ]] || die "This is for Omarchy Linux."
[[ -d "$HYPR" ]] || die "~/.config/hypr not found; is this an Omarchy machine?"
[[ -f "$HYPR/bindings.lua" ]] || die "~/.config/hypr/bindings.lua not found (Omarchy Lua config expected)."

# Refuse to double up on machines that already have hand-made macOS bindings
# (which would bind the same keys twice).
if (( ! FORCE )); then
  for f in bindings.lua windows.lua input.lua; do
    [[ -f "$HYPR/$f" ]] || continue
    if sed '/^-- BEGIN omarchy-macos /,/^-- END omarchy-macos /d' "$HYPR/$f" | grep -qiE 'macos-window-switcher|mac-keys|Mac: '; then
      die "$HYPR/$f already contains macOS shortcut customizations not managed by this installer. Re-run with --force to add the managed block anyway."
    fi
  done
fi

# ---- prerequisites for the switcher (no automatic package installs) ----
missing=()
command -v gcc >/dev/null || missing+=("gcc")
command -v make >/dev/null || missing+=("make")
command -v pkg-config >/dev/null || missing+=("pkg-config")
if command -v pkg-config >/dev/null; then
  pkg-config --exists gtk4 || missing+=("gtk4 headers")
  pkg-config --exists gtk4-layer-shell || pkg-config --exists gtk4-layer-shell-0 || missing+=("gtk4-layer-shell")
fi
if (( ${#missing[@]} )); then
  die "Missing build tools: ${missing[*]}. On Omarchy: sudo pacman -S --needed base-devel gtk4 gtk4-layer-shell"
fi

# ---- backup ----
TS="$(date +%Y%m%d-%H%M%S)"
BK="$STATE/backups/$TS"
i=1; while [[ -e "$BK" ]]; do BK="$STATE/backups/$TS-$i"; i=$((i+1)); done
mkdir -p "$BK"
backup() { # backup <path>
  local p="$1"
  [[ -e "$p" || -L "$p" ]] || { echo "absent $p" >> "$BK/MANIFEST.txt"; return 0; }
  local rel="${p#"$HOME"/}"
  mkdir -p "$BK/$(dirname "$rel")"
  cp -a "$p" "$BK/$rel"
  echo "saved  $p" >> "$BK/MANIFEST.txt"
}
backup "$HYPR/bindings.lua"
backup "$HYPR/windows.lua"
backup "$HYPR/input.lua"
backup "$BIN/macos-window-switcher"
backup "$BIN/mac-cycle-same-app"
backup "$BIN/mac-force-quit"
backup "$UIDIR"
backup "$HOME/.local/share/icons/WhiteSur-Mac"
backup "$HOME/.config/omarchy/hooks/theme-set.d/30-macos-icon-theme"
backup "$HOME/.config/qtengine/config.json"
command -v gsettings >/dev/null && gsettings get org.gnome.desktop.interface icon-theme > "$BK/gtk-icon-theme.txt" 2>/dev/null || true

cat > "$BK/UNDO.md" <<UNDO
# omarchy-macos backup ($TS)

Everything this install touched was copied here before it changed.
Lines starting with "absent" mean the file did not exist before.

Undo options:
1. Preferred: run ./uninstall.sh from the omarchy-macos repo. It removes only
   the marker-bounded blocks and files this pack installed.
2. Full restore: copy the saved files back, e.g.
     cp -a "$BK/.config/hypr/bindings.lua" "$HYPR/bindings.lua"
   and delete files listed as "absent" if the pack created them:
     ~/.local/bin/macos-window-switcher
     ~/.local/bin/mac-cycle-same-app
     ~/.local/bin/mac-force-quit
     ~/.local/share/macos-window-switcher/
     ~/.local/share/icons/WhiteSur-Mac/
     ~/.config/omarchy/hooks/theme-set.d/30-macos-icon-theme
   Then run: hyprctl reload
Previous GTK icon theme: $(cat "$BK/gtk-icon-theme.txt" 2>/dev/null || echo unknown)
UNDO
say "Backup saved to $BK"

# ---- helpers to manage marker-bounded blocks ----
strip_block() { # strip_block <file> <name>
  local f="$1" n="$2"
  [[ -f "$f" ]] || return 0
  sed -i "/^-- BEGIN omarchy-macos $n/,/^-- END omarchy-macos $n/d" "$f"
  # drop trailing blank lines so re-running never accumulates them
  sed -i -e :a -e '/^\n*$/{$d;N;ba' -e '}' "$f"
}
append_block() { # append_block <file> <blockfile>
  local f="$1" b="$2"
  touch "$f"
  [[ -s "$f" && "$(tail -c1 "$f")" != "" ]] && echo >> "$f"
  printf '\n' >> "$f"
  cat "$b" >> "$f"
}

# ---- build and install the switcher ----
say "Building native Cmd+Tab switcher"
make -s -C "$REPO/switcher" clean all
mkdir -p "$BIN" "$UIDIR"
install -m755 "$REPO/switcher/macos-window-switcher" "$BIN/macos-window-switcher"
install -m755 "$REPO/switcher/macos-window-switcher-ui" "$UIDIR/macos-window-switcher-ui"
install -m755 "$REPO/bin/mac-cycle-same-app" "$BIN/mac-cycle-same-app"
install -m755 "$REPO/bin/mac-force-quit" "$BIN/mac-force-quit"
make -s -C "$REPO/switcher" clean
say "Switcher installed"

# ---- Hyprland config blocks ----
say "Applying macOS keyboard shortcuts"
strip_block "$HYPR/bindings.lua" bindings
append_block "$HYPR/bindings.lua" "$REPO/hypr/bindings-macos.lua"
touch "$HYPR/windows.lua"
strip_block "$HYPR/windows.lua" windows
append_block "$HYPR/windows.lua" "$REPO/hypr/windows-macos.lua"
if (( WITH_TRACKPAD )); then
  touch "$HYPR/input.lua"
  strip_block "$HYPR/input.lua" trackpad
  append_block "$HYPR/input.lua" "$REPO/hypr/input-macos.lua"
  say "Trackpad block applied"
fi

# ---- icons ----
if (( ! SKIP_ICONS )); then
  say "Installing full-color macOS icon theme"
  "$REPO/icons/setup-icons.sh"
else
  say "Skipping icons (--skip-icons)"
fi

# ---- optional web apps ----
if (( WITH_WEBAPPS )); then
  say "Adding optional web apps"
  "$REPO/webapps/install-webapps.sh"
fi

# ---- reload Hyprland safely (reload only; never restarts services) ----
if (( ! NO_RELOAD )) && command -v hyprctl >/dev/null && [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
  hyprctl reload >/dev/null && say "Hyprland reloaded"
  errs="$(hyprctl configerrors 2>/dev/null || true)"
  if [[ -n "$errs" && "$errs" != "no errors" ]]; then
    printf 'Hyprland reported config errors:\n%s\n' "$errs"
    printf 'Undo: ./uninstall.sh   (backup: %s)\n' "$BK"
    exit 1
  fi
fi

printf '\n'
say "Done. Try Cmd+Tab, Cmd+Space, Cmd+Shift+4."
echo "    Undo: $REPO/uninstall.sh   (backup and notes: $BK/UNDO.md)"
