# omarchy-macos

A portable, zero-daemon **macOS-like experience pack** for **Omarchy Linux** (Hyprland with Lua configuration).

It brings macOS muscle memory, a fast native C `Cmd+Tab` app switcher, full-color macOS-style icons, and optional Apple/macOS web-app launchers to any Omarchy machine — without installing background services, rebooting, or touching hardware-specific settings.

---

## Visual Overview

### Native C `Cmd+Tab` Visual App Switcher

Hold **Cmd** and press **Tab** (or **Shift+Tab**) to cycle through open windows in **most-recently-used (MRU)** order; release **Cmd** to switch immediately.

![Cmd+Tab Visual App Switcher Preview](docs/preview-switcher.png)

- **Quick tap-and-release (`Cmd+Tab` flick):** switches straight to the previous window without waiting to draw the overlay.
- **Interactive overlay:** step with `Tab` / `Shift+Tab` / `←` / `→`, click any tile, press `Enter` to commit, or `Esc` to cancel.
- **Zero background daemons:** nothing stays resident when the switcher is closed.

### Full-Color macOS Icons (`WhiteSur-Mac` Overlay)

Replaces monochrome theme icons in the Dock and app switcher with full-color macOS icons from [WhiteSur](https://github.com/vinceliuice/WhiteSur-icon-theme) plus a bundled overlay (`WhiteSur-Mac`) and an Omarchy `theme-set.d` hook so icons stay full color across Omarchy theme changes.

![Bundled Full-Color Icons Showcase](docs/preview-icons.png)

Standard desktop apps (`Google Chrome`, `Terminal`, `Spotify`, `Slack`, `Zoom`, `WhatsApp`, `Telegram`, `Outlook`, `RustDesk`, `Obsidian`) are mapped directly to WhiteSur's full-color macOS icons, while the bundled overlay provides crisp full-color icons for `Muse` (vector SVG), the iCloud web apps, `Find My`, `iMessage`, `Jellyfin`, `Scrypted`, `Antigravity`, `Gmail`, `Remote Desktop`, `Grok Bot`, and `Grok Build`.

---

## How `Cmd+Tab` Switching Works

To keep normal `Cmd` shortcuts (`Cmd+C`, `Cmd+V`, `Cmd+L`, etc.) instantaneous while still showing a rich GTK4 overlay when needed, the switcher is split into two tiny native C binaries:

```mermaid
flowchart LR
    A[Keypress / Release] --> B["~/.local/bin/macos-window-switcher<br/>(tiny non-GTK C dispatcher)"]
    B -- "commit / cancel<br/>(no overlay open)" --> C["Exit immediately<br/>(&lt; 1 ms)"]
    B -- "next / prev<br/>(overlay already open)" --> D["Send command over<br/>Unix socket (&lt; 1 ms)"]
    B -- "next / prev<br/>(new session)" --> E["macos-window-switcher-ui<br/>(GTK4 + gtk4-layer-shell)"]
    E --> F["Bind Unix socket FIRST<br/>+ query Hyprland IPC (~0.2 ms)"]
    F -- "commit arrived<br/>during startup" --> G["Focus MRU window<br/>&amp; exit (no flicker)"]
    F -- "Cmd still held" --> H["Render translucent MRU pill<br/>with cached full-color icons"]
```

- **`~/.local/bin/macos-window-switcher`** (`switcher/launcher.c`): has **zero GTK dependencies**, so every `Cmd` release finishes in **< 1 ms**.
- **`~/.local/share/macos-window-switcher/macos-window-switcher-ui`** (`switcher/switcher.c`): links directly against `gtk4` and `gtk4-layer-shell` (no `LD_PRELOAD` wrapper), talks directly to Hyprland's IPC Unix socket (`j/clients`, `j/monitors`, `dispatch focuswindow`), and caches `.desktop` icon lookups by directory `mtime`.

---

## Keyboard Shortcuts Reference

On an Apple keyboard, **Cmd** is `Super` and **Option** is `Alt`. On a PC keyboard, use the `Windows`/`Super` key for **Cmd**.

> **Terminal safety:** Shortcuts that clash with terminal control sequences are handled safely in terminal windows (for example, `Cmd+W` closes the terminal window instead of sending `Ctrl+W`, `Cmd+K` clears the screen via `Ctrl+L`, `Cmd+Backspace` sends `Ctrl+U`, and `Cmd+T`/`Cmd+N` open a new terminal).

### App & Window Switching

| Shortcut | Action |
| --- | --- |
| `Cmd + Tab` / `Cmd + Shift + Tab` | Visual MRU app switcher (next / previous window; release `Cmd` to switch) |
| `Option + Tab` / `Option + Shift + Tab` | Switch to next / previous workspace |
| `Cmd + \`` / `Cmd + Shift + \`` | Cycle windows of the currently active app (`mac-cycle-same-app`) |
| `Cmd + Space` | Open Spotlight-style app launcher |
| `Cmd + Option + Space` | Open Omarchy root menu |
| `Cmd + H` | Minimize / hide active window |
| `Cmd + Ctrl + F` | Toggle fullscreen |
| `Cmd + Option + Esc` | Force quit active app (`mac-force-quit`) |
| `Cmd + Ctrl + Q` | Lock screen |
| `Cmd + Ctrl + Space` | Emoji & symbols picker |

### Browser, Tabs & Editing

*(Omarchy already provides `Cmd+C`, `Cmd+V`, `Cmd+X`, `Cmd+A`, and `Cmd+Q` natively.)*

| Shortcut | Action | Terminal behavior |
| --- | --- | --- |
| `Cmd + Z` / `Cmd + Shift + Z` | Undo / Redo | Same |
| `Cmd + Shift + V` | Paste without formatting | Same |
| `Cmd + T` / `Cmd + Shift + T` | New tab / Reopen closed tab | `Cmd+T` opens new terminal |
| `Cmd + W` | Close tab | Closes terminal window |
| `Cmd + N` / `Cmd + Shift + N` | New window / New incognito window | `Cmd+N` opens new terminal |
| `Cmd + R` / `Cmd + Shift + R` | Reload / Hard reload | No-op (preserves `Ctrl+R`) |
| `Cmd + L` | Focus address bar | No-op |
| `Cmd + F` / `Cmd + G` / `Cmd + Shift + G` | Find / Find next / Find previous | No-op |
| `Cmd + S` / `Cmd + O` / `Cmd + P` | Save / Open / Print | No-op |
| `Cmd + B` / `Cmd + I` / `Cmd + U` | Bold / Italic / Underline | No-op |
| `Cmd + K` | Insert link / quick search | Clear screen (`Ctrl+L`) |
| `Cmd + D` / `Cmd + ,` | Bookmark / Preferences | No-op |
| `Cmd + [` / `Cmd + ]` | Browser Back / Forward | No-op |
| `Cmd + Shift + [` / `Cmd + Shift + ]` | Previous / Next tab | No-op |
| `Cmd + Option + ←` / `Cmd + Option + →` | Previous / Next tab | No-op |
| `Cmd + Option + I` / `J` / `U` | DevTools / JS Console / View Source | No-op |
| `Cmd + +` / `Cmd + -` / `Cmd + 0` | Zoom in / Zoom out / Actual size | Same |

### Cursor Movement & Deletion

| Shortcut | Action |
| --- | --- |
| `Cmd + ←` / `Cmd + →` | Jump to start / end of line (add `Shift` to select) |
| `Cmd + ↑` / `Cmd + ↓` | Jump to top / bottom of document (add `Shift` to select) |
| `Option + ←` / `Option + →` | Jump word left / right (add `Shift` to select) |
| `Option + Backspace` | Delete previous word |
| `Cmd + Backspace` | Delete to start of line (`Ctrl+U` in terminals) |

### Screenshots & Screen Recording

| Shortcut | Action |
| --- | --- |
| `Cmd + Shift + 3` | Full-screen screenshot (saved + copied to clipboard) |
| `Cmd + Shift + 4` | Region selection screenshot (saved + copied to clipboard) |
| `Cmd + Shift + 5` | Screenshot & screen recording menu |
| `Cmd + Ctrl + Shift + 3` | Full-screen screenshot to clipboard only |
| `Cmd + Ctrl + Shift + 4` | Region selection screenshot to clipboard only |

---

## Requirements

- **Omarchy Linux** using the Lua Hyprland config (`~/.config/hypr/bindings.lua`).
- **Build tools** for compiling the native C switcher: `gcc`, `make`, `pkg-config`, `gtk4`, and `gtk4-layer-shell`.
  ```bash
  sudo pacman -S --needed base-devel gtk4 gtk4-layer-shell
  ```
- **`git`** (only if WhiteSur is not already installed; cloned from `vinceliuice/WhiteSur-icon-theme`).

---

## Quick Start & Install Options

```bash
git clone https://github.com/jcafazzo/omarchy-macos.git && cd omarchy-macos && ./install.sh
```

*(Or with GitHub CLI: `gh repo clone jcafazzo/omarchy-macos && cd omarchy-macos && ./install.sh`.)*

### Installer Flags

| Flag | Effect |
| --- | --- |
| *(none)* | Installs macOS shortcuts, native C `Cmd+Tab` switcher, helper scripts, and `WhiteSur-Mac` full-color icons + theme hook. |
| `--with-webapps` | Also installs optional macOS-style web-app launchers (never overwrites existing launchers with the same name). |
| `--with-trackpad` | Also appends Mac-style trackpad settings (natural scrolling, two-finger right-click, tap-to-click, Mac-direction three-finger workspace swipe) to `~/.config/hypr/input.lua`. |
| `--skip-icons` | Skip WhiteSur / `WhiteSur-Mac` icon theme installation and GTK/Qt theme updates. |
| `--force` | Proceed even if `~/.config/hypr/bindings.lua` already has hand-written macOS shortcuts (note: remove old blocks first to avoid duplicate bindings). |
| `--no-reload` | Skip `hyprctl reload` at the end of installation. |
| `--uninstall` | Same as running `./uninstall.sh`. |

### Optional Web Apps (`--with-webapps`)

Adds desktop launchers backed by `omarchy-launch-webapp` for:
- **Apple iCloud:** Photos, Notes, Reminders, Calendar, Mail, Drive, Pages, Numbers, Keynote, Find My
- **Messaging & Apps:** iMessage (via [BlueBubbles Web](https://bluebubbles.app/web/)), Telegram, Muse, Antigravity, Scrypted
- **Self-hosted services (opt-in via env vars):**
  ```bash
  JELLYFIN_URL=http://your-server:8096/web/ \
  SCRYPTED_URL=https://your-scrypted-host/ \
  ./install.sh --with-webapps
  ```
  Jellyfin is skipped unless `JELLYFIN_URL` is provided.

---

## Safety, Backups & Uninstall

- **Idempotent:** Re-running `./install.sh` cleanly replaces its own `-- BEGIN omarchy-macos ... -- END omarchy-macos ...` blocks without duplicating lines.
- **Automatic backups:** Before modifying anything, `./install.sh` backs up every affected file to:
  ```
  ~/.local/share/omarchy-macos/backups/<YYYYMMDD-HHMMSS>/
  ```
  along with an `UNDO.md` containing exact restore commands.
- **Clean uninstall:**
  ```bash
  ./uninstall.sh
  ```
  Removes only the marked Hyprland blocks, installed binaries, `WhiteSur-Mac` overlay, theme hook, and web apps created by this pack, and restores your previous GTK/Qt icon theme. Backups and the base `WhiteSur` icon theme are preserved.

### What This Pack Intentionally Does *Not* Touch

To remain safe and portable across laptops and desktops, this pack never modifies:
- Monitor resolutions, refresh rates, or HiDPI scaling
- Battery charge limits, lid-close actions, or power/thermal profiles
- Font sizes, cursor themes, or window titlebar themes
- Networking, SSH, Tailscale, remote desktop, or system-level services

---

## Repository Layout

```text
omarchy-macos/
├── install.sh                 # Idempotent installer with automatic backups + UNDO.md
├── uninstall.sh               # Cleanly reverts all managed blocks, binaries, icons & web apps
├── docs/
│   ├── preview-switcher.png   # Visual preview of the Cmd+Tab MRU overlay
│   └── preview-icons.png      # Showcase of bundled full-color icons
├── hypr/
│   ├── bindings-macos.lua     # Marker-bounded macOS keyboard shortcuts
│   ├── windows-macos.lua      # Switch-on-launch workspace rules template (comments only)
│   └── input-macos.lua        # Optional Mac-style trackpad block (--with-trackpad)
├── switcher/
│   ├── Makefile               # Compiles launcher + GTK4 layer-shell UI
│   ├── launcher.c             # Non-GTK fast dispatcher (<1 ms commit/cancel/forward)
│   └── switcher.c             # Native C GTK4 + gtk4-layer-shell MRU overlay
├── bin/
│   ├── mac-cycle-same-app     # Cmd+` same-application window cycler
│   └── mac-force-quit         # Cmd+Option+Esc force-quit helper
├── icons/
│   ├── index.theme            # WhiteSur-Mac theme inheriting full-color WhiteSur
│   ├── setup-icons.sh         # Installs WhiteSur (if missing) + WhiteSur-Mac overlay
│   ├── scalable/              # Vector icons (e.g. muse.svg)
│   └── 256x256/               # Bundled full-color PNG icons
├── hooks/
│   └── 30-macos-icon-theme    # Omarchy theme-set.d hook to preserve WhiteSur-Mac
└── webapps/
    └── install-webapps.sh     # Optional macOS-style web app launchers (--with-webapps)
```

---

## License & Trademarks

- All scripts, configuration files, and C source code in this repository are released under the [MIT License](LICENSE).
- The [WhiteSur icon theme](https://github.com/vinceliuice/WhiteSur-icon-theme) is installed separately by `icons/setup-icons.sh` under its upstream GPL-3.0 license.
- Product names, logos, and icons included for web-app and desktop launchers remain the trademarks and property of their respective owners and are provided solely for personal desktop launcher identification.
