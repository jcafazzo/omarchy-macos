# omarchy-macos

A portable macOS-like experience pack for **Omarchy Linux** (Hyprland, Lua config).

It adds:

- **macOS keyboard shortcuts** on the Command (Super) key: Cmd+C/V/X/A (Omarchy built-in), Cmd+Z / Cmd+Shift+Z, Cmd+W, Cmd+Q (Omarchy default), Cmd+T, Cmd+R, Cmd+L, Cmd+F, Cmd+N, Cmd+S, tab switching, word/line cursor movement, zoom, and **Cmd+Shift+3 / 4 / 5** screenshots.
- **Cmd+Space** opens the app launcher (Spotlight-style); Cmd+Option+Space opens the Omarchy menu.
- A **native C Cmd+Tab switcher**: a macOS-style most-recently-used visual overlay (GTK4 + gtk4-layer-shell). Releasing Cmd switches. A quick tap-and-release switches immediately without drawing the overlay. Option+Tab moves between workspaces. Cmd+` cycles windows of the same app. No background services.
- **Full-color macOS icons**: the WhiteSur icon theme plus a small overlay (`WhiteSur-Mac`) with full-color icons for Chrome, Terminal, Spotify, Slack, Zoom, WhatsApp, Telegram, Outlook, RustDesk, Obsidian, and bundled icons for Muse, the iCloud apps, Find My, iMessage, Jellyfin, Scrypted, Antigravity and Grok Bot. An Omarchy theme-set hook keeps the icons after theme changes.
- Optional **macOS-style web apps** (iCloud Photos/Notes/Reminders and more, iMessage via BlueBubbles web, Telegram, Muse, Scrypted, Antigravity, Jellyfin).
- Optional **Mac-style trackpad** settings (natural scrolling, two-finger right-click, tap to click, Mac-direction three-finger swipe).

Nothing runs in the background, nothing reboots, and every change is reversible.

## Requirements

- Omarchy Linux with the Lua Hyprland config (`~/.config/hypr/bindings.lua`).
- Build tools for the switcher: `gcc`, `make`, `pkg-config`, GTK4 and gtk4-layer-shell development files.
  On Omarchy: `sudo pacman -S --needed base-devel gtk4 gtk4-layer-shell`
- `git` (only if WhiteSur is not already installed; it is cloned from https://github.com/vinceliuice/WhiteSur-icon-theme).

## Install

This repository is private, so clone it with an account that has access:

```bash
gh repo clone OWNER/omarchy-macos && cd omarchy-macos && ./install.sh
```

(Replace `OWNER` with the GitHub account that owns the repo. Without `gh`: `git clone https://github.com/OWNER/omarchy-macos.git`.)

Options:

| Flag | Effect |
| --- | --- |
| `--with-webapps` | Also add the optional web-app launchers (existing launchers with the same name are left alone). |
| `--skip-icons` | Do not install or change the icon theme. |
| `--with-trackpad` | Also add the optional Mac-style trackpad block to `~/.config/hypr/input.lua`. |
| `--force` | Continue even if the config already has hand-written macOS shortcuts (they would otherwise be bound twice). |
| `--no-reload` | Do not run `hyprctl reload` at the end. |
| `--uninstall` | Same as `./uninstall.sh`. |

Web apps for self-hosted services: Jellyfin is only added when you give its address, e.g.
`JELLYFIN_URL=http://your-server:8096/web/ ./install.sh --with-webapps`. Override Scrypted with `SCRYPTED_URL=...`.

The installer is safe to re-run: it replaces its own marked blocks instead of adding duplicates.

## What it changes

| Location | Change |
| --- | --- |
| `~/.config/hypr/bindings.lua` | Appends a block between `-- BEGIN omarchy-macos bindings` and `-- END omarchy-macos bindings`. |
| `~/.config/hypr/windows.lua` | Appends a comment-only block explaining switch-on-launch workspace rules (no behaviour change by itself). |
| `~/.config/hypr/input.lua` | Only with `--with-trackpad`: appends a marked trackpad block. |
| `~/.local/bin/` | `macos-window-switcher`, `mac-cycle-same-app`, `mac-force-quit` |
| `~/.local/share/macos-window-switcher/` | `macos-window-switcher-ui` |
| `~/.local/share/icons/WhiteSur-Mac/` | Icon overlay (WhiteSur itself is installed if missing and is kept on uninstall). |
| `~/.config/omarchy/hooks/theme-set.d/30-macos-icon-theme` | Keeps the icon theme across Omarchy theme changes. |
| GTK / Qt icon theme | Set to `WhiteSur-Mac` (previous choice remembered). |

Before changing anything, the installer copies the affected files to
`~/.local/share/omarchy-macos/backups/<timestamp>/` and writes an `UNDO.md` there.

## Uninstall

```bash
./uninstall.sh
```

This removes only the marked config blocks, the installed binaries, the icon overlay, the hook and the web apps this pack added, and restores the previous icon theme. Backups are kept.

## Notes

- On an Apple keyboard the Command key is Super. On a PC keyboard, use the Windows/Super key.
- Shortcuts are not applied inside terminals when they would clash with terminal control keys (for example Cmd+W in a terminal closes the window instead of sending Ctrl+W).
- The pack deliberately does not touch display scaling, monitors, battery, lid, text size or power settings.

## Repository layout

```
install.sh / uninstall.sh
hypr/        bindings-macos.lua, windows-macos.lua, input-macos.lua (optional)
switcher/    launcher.c (dispatcher), switcher.c (GTK4 overlay), Makefile
bin/         mac-cycle-same-app, mac-force-quit
icons/       index.theme, setup-icons.sh, scalable/, 256x256/
hooks/       30-macos-icon-theme
webapps/     install-webapps.sh
```
