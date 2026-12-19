-- BEGIN omarchy-macos bindings (managed by omarchy-macos install.sh; remove with uninstall.sh)
-- macOS-style keyboard shortcuts for Omarchy (Hyprland, Lua config).
-- SUPER = Command on an Apple keyboard (the Windows/Super key on a PC keyboard); ALT = Option.
-- Omarchy already maps Cmd+C/V/X/A (universal clipboard) and Cmd+Q / Cmd+M.
do
  -- Cmd+Space opens the app launcher (Spotlight-style); Cmd+Option+Space opens the Omarchy menu.
  o.rebind("SUPER + SPACE", "Apps", { ipc = "omarchy.dock.apps" })
  o.rebind("SUPER + ALT + SPACE", "Omarchy menu", { menu = "root" })

  local function mk_send(mods, key)
    return function()
      hl.dispatch(hl.dsp.send_key_state({ mods = mods, key = key, state = "down" }))
      hl.timer(function()
        hl.dispatch(hl.dsp.send_key_state({ mods = mods, key = key, state = "up" }))
      end, { timeout = 50, type = "oneshot" })
    end
  end

  local function is_terminal()
    local window = hl.get_active_window()
    if not window then return false end
    for _, tag in ipairs(window.tags or {}) do
      if tag:gsub("%*$", "") == "terminal" then return true end
    end
    return false
  end

  -- term: nil = do nothing in a terminal (Ctrl+W/R/S/... mean something else there);
  --       "same" = send the same keys; {mods, key} = send those instead; function = run it.
  local function xlate(chord, desc, mods, key, term, opts)
    local send = mk_send(mods, key)
    local tsend = type(term) == "table" and mk_send(term[1], term[2]) or nil
    local function handler()
      if is_terminal() then
        if term == "same" then send()
        elseif type(term) == "function" then term()
        elseif tsend then tsend() end
      else
        send()
      end
    end
    hl.unbind(chord)
    if opts then o.bind(chord, "Mac: " .. desc, handler, opts) else o.bind(chord, "Mac: " .. desc, handler) end
  end

  local function sys(chord, desc, action, opts)
    hl.unbind(chord)
    if opts then o.bind(chord, "Mac: " .. desc, action, opts) else o.bind(chord, "Mac: " .. desc, action) end
  end

  local function new_terminal() hl.dispatch(hl.dsp.exec_cmd("xdg-terminal-exec")) end
  local function close_window() hl.dispatch(hl.dsp.window.close()) end
  local REP = { repeating = true }
  local bin = (os.getenv("HOME") or "") .. "/.local/bin/"

  -- Undo / redo
  xlate("SUPER + Z", "Undo", "CTRL", "Z", "same")
  xlate("SUPER + SHIFT + Z", "Redo", "CTRL SHIFT", "Z", "same")

  -- Browser / document shortcuts
  xlate("SUPER + R", "Reload", "CTRL", "R")
  xlate("SUPER + SHIFT + R", "Hard reload", "CTRL SHIFT", "R")
  xlate("SUPER + T", "New tab", "CTRL", "T", new_terminal)
  xlate("SUPER + SHIFT + T", "Reopen closed tab", "CTRL SHIFT", "T")
  xlate("SUPER + W", "Close tab / window", "CTRL", "W", close_window)
  xlate("SUPER + N", "New window", "CTRL", "N", new_terminal)
  xlate("SUPER + SHIFT + N", "New incognito window", "CTRL SHIFT", "N")
  xlate("SUPER + L", "Address bar", "CTRL", "L")
  xlate("SUPER + F", "Find", "CTRL", "F")
  xlate("SUPER + G", "Find next", "CTRL", "G")
  xlate("SUPER + SHIFT + G", "Find previous", "CTRL SHIFT", "G")
  xlate("SUPER + S", "Save", "CTRL", "S")
  xlate("SUPER + O", "Open", "CTRL", "O")
  xlate("SUPER + P", "Print", "CTRL", "P")
  xlate("SUPER + B", "Bold", "CTRL", "B")
  xlate("SUPER + I", "Italic", "CTRL", "I")
  xlate("SUPER + U", "Underline", "CTRL", "U")
  xlate("SUPER + K", "Link / search (terminal: clear screen)", "CTRL", "K", { "CTRL", "L" })
  xlate("SUPER + D", "Bookmark", "CTRL", "D")
  xlate("SUPER + SHIFT + V", "Paste without formatting", "CTRL SHIFT", "V", "same")
  xlate("SUPER + comma", "Preferences", "CTRL", "comma")
  xlate("SUPER + ALT + I", "Developer tools", "CTRL SHIFT", "I")
  xlate("SUPER + ALT + J", "JavaScript console", "CTRL SHIFT", "J")
  xlate("SUPER + ALT + U", "View source", "CTRL", "U")
  xlate("SUPER + SHIFT + BACKSPACE", "Clear browsing data", "CTRL SHIFT", "Delete")

  -- Tabs and history (Cmd+Shift+[ / ] and Cmd+[ / ] use keycodes 34 and 35)
  xlate("SUPER + SHIFT + code:34", "Previous tab", "CTRL", "Page_Up")
  xlate("SUPER + SHIFT + code:35", "Next tab", "CTRL", "Page_Down")
  xlate("SUPER + ALT + LEFT", "Previous tab", "CTRL", "Page_Up")
  xlate("SUPER + ALT + RIGHT", "Next tab", "CTRL", "Page_Down")
  xlate("SUPER + code:34", "Back", "ALT", "Left")
  xlate("SUPER + code:35", "Forward", "ALT", "Right")

  -- Cursor movement and deletion
  xlate("SUPER + LEFT", "Line start", "", "Home", "same")
  xlate("SUPER + RIGHT", "Line end", "", "End", "same")
  xlate("SUPER + SHIFT + LEFT", "Select to line start", "SHIFT", "Home", "same")
  xlate("SUPER + SHIFT + RIGHT", "Select to line end", "SHIFT", "End", "same")
  xlate("SUPER + UP", "Document top", "CTRL", "Home")
  xlate("SUPER + DOWN", "Document bottom", "CTRL", "End")
  xlate("SUPER + SHIFT + UP", "Select to document top", "CTRL SHIFT", "Home")
  xlate("SUPER + SHIFT + DOWN", "Select to document bottom", "CTRL SHIFT", "End")
  xlate("ALT + LEFT", "Word left", "CTRL", "Left", "same", REP)
  xlate("ALT + RIGHT", "Word right", "CTRL", "Right", "same", REP)
  xlate("ALT + SHIFT + LEFT", "Select word left", "CTRL SHIFT", "Left", "same", REP)
  xlate("ALT + SHIFT + RIGHT", "Select word right", "CTRL SHIFT", "Right", "same", REP)
  xlate("ALT + BACKSPACE", "Delete word", "CTRL", "BackSpace", { "ALT", "BackSpace" }, REP)

  -- Cmd+Backspace: select to line start, then delete (terminal: Ctrl+U)
  do
    local function key_once(mods, key, delay)
      hl.timer(function()
        hl.dispatch(hl.dsp.send_key_state({ mods = mods, key = key, state = "down" }))
      end, { timeout = delay, type = "oneshot" })
      hl.timer(function()
        hl.dispatch(hl.dsp.send_key_state({ mods = mods, key = key, state = "up" }))
      end, { timeout = delay + 40, type = "oneshot" })
    end
    local tsend = mk_send("CTRL", "U")
    hl.unbind("SUPER + BACKSPACE")
    o.bind("SUPER + BACKSPACE", "Mac: Delete to line start", function()
      if is_terminal() then tsend() return end
      key_once("SHIFT", "Home", 1)
      key_once("", "BackSpace", 100)
    end)
  end

  -- Zoom (Cmd+= is keycode 21, Cmd+- is 20, Cmd+0 is 19)
  xlate("SUPER + code:21", "Zoom in", "CTRL", "equal", "same")
  xlate("SUPER + SHIFT + code:21", "Zoom in", "CTRL", "equal", "same")
  xlate("SUPER + code:20", "Zoom out", "CTRL", "minus", "same")
  xlate("SUPER + code:19", "Actual size", "CTRL", "0", "same")

  -- System
  sys("SUPER + H", "Hide window", "omarchy-hyprland-window-minimize")
  sys("SUPER + SHIFT + code:12", "Screenshot, full screen (saved + clipboard)", "omarchy-capture-screenshot fullscreen")
  sys("SUPER + SHIFT + code:13", "Screenshot, selection (saved + clipboard)", "omarchy-capture-screenshot region")
  sys("SUPER + SHIFT + code:14", "Screenshot / recording menu", { menu = "capture" })
  sys("SUPER + CTRL + SHIFT + code:12", "Screenshot full screen to clipboard", "omarchy-capture-screenshot fullscreen copy")
  sys("SUPER + CTRL + SHIFT + code:13", "Screenshot selection to clipboard", "omarchy-capture-screenshot region copy")
  sys("SUPER + CTRL + Q", "Lock screen", "omarchy-system-lock")
  sys("SUPER + CTRL + F", "Toggle full screen", hl.dsp.window.fullscreen({ mode = "fullscreen" }))
  sys("SUPER + ALT + ESCAPE", "Force quit active app", bin .. "mac-force-quit")
  sys("SUPER + CTRL + SPACE", "Emoji and symbols", { panel = "omarchy.emojis" })

  -- Cmd+backtick cycles windows of the same app
  hl.unbind("SUPER + code:49")
  hl.unbind("SUPER + SHIFT + code:49")
  o.bind("SUPER + code:49", "Mac: Cycle windows of active app", bin .. "mac-cycle-same-app next")
  o.bind("SUPER + SHIFT + code:49", "Mac: Cycle windows of active app (reverse)", bin .. "mac-cycle-same-app prev")

  -- Cmd+Tab = macOS-style visual MRU app switcher; Option+Tab = next/previous workspace
  hl.unbind("SUPER + TAB")
  hl.unbind("SUPER + SHIFT + TAB")
  hl.unbind("ALT + TAB")
  hl.unbind("ALT + SHIFT + TAB")
  o.bind("SUPER + TAB", "Mac: Visual app switcher (MRU next)", bin .. "macos-window-switcher next")
  o.bind("SUPER + SHIFT + TAB", "Mac: Visual app switcher (MRU previous)", bin .. "macos-window-switcher prev")
  o.bind("SUPER_L", "Mac: App switcher commit on Cmd release", bin .. "macos-window-switcher commit", { release = true, ignore_mods = true, transparent = true, non_consuming = true })
  o.bind("SUPER_R", "Mac: App switcher commit on Cmd release", bin .. "macos-window-switcher commit", { release = true, ignore_mods = true, transparent = true, non_consuming = true })
  o.bind("ALT + TAB", "Next workspace", hl.dsp.focus({ workspace = "e+1" }))
  o.bind("ALT + SHIFT + TAB", "Previous workspace", hl.dsp.focus({ workspace = "e-1" }))
end
-- END omarchy-macos bindings
