#!/usr/bin/env bash
# omarchy-macos optional web apps (macOS-style launchers backed by Omarchy web apps).
# Usage: install-webapps.sh [--remove]
#   JELLYFIN_URL=http://your-server:8096/web/   ./install-webapps.sh   # adds Jellyfin
#   SCRYPTED_URL=https://your-scrypted/        ./install-webapps.sh   # overrides Scrypted URL
# Existing launchers with the same name are never overwritten.
set -euo pipefail

APPS="$HOME/.local/share/applications"
STATE="$HOME/.local/share/omarchy-macos"
LIST="$STATE/webapps-installed.txt"
MARK="X-Omarchy-Macos-Pack=true"
mkdir -p "$APPS" "$STATE"

if [[ "${1:-}" == "--remove" ]]; then
  if [[ -f "$LIST" ]]; then
    while IFS= read -r f; do
      if [[ -n "$f" && -f "$f" ]] && grep -q "^$MARK$" "$f"; then rm -f "$f"; echo "  removed $(basename "$f")"; fi
    done < "$LIST"
    rm -f "$LIST"
  fi
  command -v update-desktop-database >/dev/null && update-desktop-database "$APPS" >/dev/null 2>&1 || true
  exit 0
fi

command -v omarchy-launch-webapp >/dev/null || { echo "omarchy-launch-webapp not found; is this Omarchy?" >&2; exit 1; }

# name|url|icon
ENTRIES=(
  "iCloud Photos|https://www.icloud.com/photos/|icloud-photos"
  "iCloud Notes|https://www.icloud.com/notes/|icloud-notes"
  "iCloud Reminders|https://www.icloud.com/reminders/|icloud-reminders"
  "iCloud Calendar|https://www.icloud.com/calendar/|icloud-calendar"
  "iCloud Mail|https://www.icloud.com/mail/|icloud-mail"
  "iCloud Drive|https://www.icloud.com/iclouddrive/|icloud-drive"
  "iCloud Pages|https://www.icloud.com/pages/|icloud-pages"
  "iCloud Numbers|https://www.icloud.com/numbers/|icloud-numbers"
  "iCloud Keynote|https://www.icloud.com/keynote/|icloud-keynote"
  "Find My|https://www.icloud.com/find/|find-my"
  "iMessage|https://bluebubbles.app/web/|imessage"
  "Telegram|https://web.telegram.org/a/|telegram"
  "Muse|https://muse.ai/|muse"
  "Antigravity|https://antigravity.google.com/|antigravity"
  "Scrypted|${SCRYPTED_URL:-https://nvr.scrypted.app/}|scrypted"
)
if [[ -n "${JELLYFIN_URL:-}" ]]; then
  ENTRIES+=("Jellyfin|$JELLYFIN_URL|jellyfin")
else
  echo "  Jellyfin skipped (self-hosted): set JELLYFIN_URL=http://your-server:8096/web/ to add it"
fi

touch "$LIST"
for e in "${ENTRIES[@]}"; do
  IFS='|' read -r name url icon <<< "$e"
  f="$APPS/$name.desktop"
  if [[ -e "$f" ]]; then
    echo "  exists, left alone: $name"
    continue
  fi
  cat > "$f" <<DESK
[Desktop Entry]
Version=1.0
Name=$name
Comment=$name
Exec=omarchy-launch-webapp "$url"
Terminal=false
Type=Application
Icon=$icon
StartupNotify=true
$MARK
DESK
  chmod 755 "$f"
  grep -qxF "$f" "$LIST" || printf '%s\n' "$f" >> "$LIST"
  echo "  added: $name"
done
command -v update-desktop-database >/dev/null && update-desktop-database "$APPS" >/dev/null 2>&1 || true
