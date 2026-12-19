#!/usr/bin/env bash
# omarchy-macos icon setup: WhiteSur (full color) + WhiteSur-Mac overlay.
# Called by install.sh; can also be run on its own. Idempotent.
#   setup-icons.sh            install/refresh the icon theme and apply it
#   setup-icons.sh --restore  put back the icon theme recorded before install
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
THEME=WhiteSur-Mac
ICONS="$HOME/.local/share/icons"
DEST="$ICONS/$THEME"
STATE="$HOME/.local/share/omarchy-macos"
HOOK_DIR="$HOME/.config/omarchy/hooks/theme-set.d"
QT="$HOME/.config/qtengine/config.json"

log() { printf '  %s\n' "$*"; }

if [[ "${1:-}" == "--restore" ]]; then
  prev_gtk="$(cat "$STATE/prev-gtk-icon-theme" 2>/dev/null || true)"
  prev_qt="$(cat "$STATE/prev-qt-icon-theme" 2>/dev/null || true)"
  if [[ -n "$prev_gtk" ]] && command -v gsettings >/dev/null; then
    gsettings set org.gnome.desktop.interface icon-theme "$prev_gtk" && log "GTK icon theme restored to $prev_gtk"
  fi
  if [[ -f "$QT" ]] && grep -q "\"iconTheme\": \"$THEME\"" "$QT"; then
    sed -i "s/\"iconTheme\": \"$THEME\"/\"iconTheme\": \"${prev_qt:-Adwaita}\"/" "$QT" && log "Qt icon theme restored to ${prev_qt:-Adwaita}"
  fi
  exit 0
fi

# 1. Base WhiteSur theme (cloned from upstream if missing).
if [[ ! -f "$ICONS/WhiteSur/index.theme" && ! -f /usr/share/icons/WhiteSur/index.theme ]]; then
  command -v git >/dev/null || { echo "git is required to fetch WhiteSur icons" >&2; exit 1; }
  tmp="$(mktemp -d)"
  log "Downloading WhiteSur icon theme..."
  git clone --depth 1 https://github.com/vinceliuice/WhiteSur-icon-theme.git "$tmp/WhiteSur-icon-theme" >/dev/null 2>&1
  ( cd "$tmp/WhiteSur-icon-theme" && ./install.sh -d "$ICONS" >/dev/null 2>&1 ) || {
    echo "WhiteSur install failed; install it manually from https://github.com/vinceliuice/WhiteSur-icon-theme" >&2
    rm -rf "$tmp"; exit 1; }
  rm -rf "$tmp"
  log "WhiteSur installed"
else
  log "WhiteSur already present"
fi
BASE="$ICONS/WhiteSur"
[[ -d "$BASE" ]] || BASE=/usr/share/icons/WhiteSur

# 2. Overlay theme.
mkdir -p "$DEST/apps/scalable" "$DEST/256x256/apps"
install -m644 "$HERE/index.theme" "$DEST/index.theme"

# Map app icon names to full-color WhiteSur icons: <overlay name> <WhiteSur name>
MAP="
google-chrome google-chrome
obsidian obsidian
omarchy-spotify spotify
omarchy-terminal utilities-terminal
outlook ms-outlook
rustdesk rustdesk
slack slack
telegram telegram
whatsapp whatsapp
zoom Zoom
"
while read -r name target; do
  [[ -z "$name" ]] && continue
  src=""
  for cand in "$BASE/apps/scalable/$target.svg" "$BASE/apps/scalable/$target.png"; do
    [[ -e "$cand" ]] && { src="$cand"; break; }
  done
  if [[ -z "$src" ]]; then log "note: WhiteSur has no $target icon; leaving $name alone"; continue; fi
  ln -sfn "$src" "$DEST/apps/scalable/$name.${src##*.}"
done <<< "$MAP"

# 3. Bundled custom full-color icons (Muse, iCloud apps, iMessage, Jellyfin, ...).
for f in "$HERE"/scalable/*.svg; do [[ -e "$f" ]] && install -m644 "$f" "$DEST/apps/scalable/"; done
for f in "$HERE"/256x256/*.png;  do [[ -e "$f" ]] && install -m644 "$f" "$DEST/256x256/apps/"; done

# 4. Grok Bot: use the app's own full-color PNG if it is installed on this machine.
for pair in "grok-bot" "omarchy-agent-grok"; do
  for cand in "$ICONS/hicolor/256x256/apps/$pair.png" "/usr/share/icons/hicolor/256x256/apps/$pair.png" \
              "$ICONS/hicolor/512x512/apps/$pair.png" "/usr/share/pixmaps/$pair.png"; do
    if [[ -f "$cand" && "$cand" != "$DEST/256x256/apps/$pair.png" ]] && ! grep -q '<svg' "$cand" 2>/dev/null; then
      install -m644 "$cand" "$DEST/256x256/apps/$pair.png"; break
    fi
  done
done

if command -v gtk4-update-icon-cache >/dev/null; then gtk4-update-icon-cache -q -f "$DEST" 2>/dev/null || true
elif command -v gtk-update-icon-cache >/dev/null; then gtk-update-icon-cache -q -f "$DEST" 2>/dev/null || true
fi

# 5. Apply the theme (remember the previous choice once, for uninstall).
mkdir -p "$STATE"
if command -v gsettings >/dev/null; then
  cur="$(gsettings get org.gnome.desktop.interface icon-theme 2>/dev/null | sed "s/^'//; s/'$//" || true)"
  [[ -n "$cur" && "$cur" != "$THEME" && ! -f "$STATE/prev-gtk-icon-theme" ]] && printf '%s\n' "$cur" > "$STATE/prev-gtk-icon-theme"
  gsettings set org.gnome.desktop.interface icon-theme "$THEME" || true
fi
if [[ -f "$QT" ]]; then
  cur_qt="$(grep -o '"iconTheme": *"[^"]*"' "$QT" | sed 's/.*"\([^"]*\)"$/\1/' || true)"
  [[ -n "$cur_qt" && "$cur_qt" != "$THEME" && ! -f "$STATE/prev-qt-icon-theme" ]] && printf '%s\n' "$cur_qt" > "$STATE/prev-qt-icon-theme"
  if [[ -n "$cur_qt" ]]; then
    sed -i "s/\"iconTheme\": *\"[^\"]*\"/\"iconTheme\": \"$THEME\"/" "$QT"
  fi
fi

# 6. Theme-set hook so Omarchy theme changes keep the macOS icons.
mkdir -p "$HOOK_DIR"
install -m755 "$HERE/../hooks/30-macos-icon-theme" "$HOOK_DIR/30-macos-icon-theme"
log "Icon theme $THEME installed and applied"
