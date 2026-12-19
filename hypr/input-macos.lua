-- BEGIN omarchy-macos trackpad (managed by omarchy-macos install.sh; remove with uninstall.sh)
-- OPTIONAL: macOS-style trackpad and three-finger swipe for Omarchy (installed by ./install.sh --with-trackpad).
hl.config({
  input = {
    touchpad = {
      natural_scroll = true,
      clickfinger_behavior = true, -- two-finger click is a right-click
      tap_to_click = true,
    },
  },
})

-- Three-finger swipe direction like a Mac with natural scrolling:
-- swipe left -> next workspace, swipe right -> previous workspace.
hl.gesture({ fingers = 3, direction = "left", action = "unset" })
hl.gesture({ fingers = 3, direction = "right", action = "unset" })
hl.gesture({ fingers = 3, direction = "left", action = function() hl.dispatch(hl.dsp.focus({ workspace = "r+1" })) end })
hl.gesture({ fingers = 3, direction = "right", action = function() hl.dispatch(hl.dsp.focus({ workspace = "r-1" })) end })
-- END omarchy-macos trackpad
