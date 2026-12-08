# Owl — Keep Awake

Owl pauses automatic desktop idle lock and the screensaver through
`org.freedesktop.ScreenSaver` for **30 minutes**, **1 hour**, **2 hours**, or
**indefinitely**, without changing your system power settings, Omarchy's
`stay-awake` toggle, or other applications' inhibitors.

## Ways to control Owl

1. **Native Omarchy bar widget (`westfarthing.bar`)** — click `󰏒` on the bar to
   choose `30m`, `1h`, `2h`, `∞`, or `Stop` (or right-click `󰏒` to toggle
   indefinite watch immediately). See the [bar widget guide](bar-widget.md).
2. **System tray (`westfarthing --tray`)** — open the Westfarthing tray menu
   and select a duration under **Owl**, or choose **Stop Owl**. Opening or
   closing other Westfarthing tool windows never interrupts an active tray or
   bar Owl session.
3. **Standalone window (`westfarthing --window`)** — search **Owl — Keep Awake**
   in the app launcher or run `westfarthing --window`. Keep the window open for
   its session; closing it releases that window's inhibitor.

## Session ownership and safety

- **Scoped D-Bus inhibitor:** Each Owl session holds its own D-Bus connection to
  `org.freedesktop.ScreenSaver`. Manual lock (`omarchy system lock`) and manual
  suspend continue to work normally.
- **Automatic cleanup:** Timed sessions expire automatically. Quitting, closing
  the standalone window, or an unexpected process exit immediately closes the
  D-Bus connection and releases the inhibitor cookie so the desktop can never be
  left stuck awake.
- **Idle-service restart detection:** If `org.freedesktop.ScreenSaver` restarts
  (for example, after `omarchy restart shell`), Owl clears the stale session and
  reports a visible notice so you can start a fresh timer.

## Window shortcuts (`westfarthing --window`)

| Shortcut | Action |
| --- | --- |
| `Space` | Start or stop Owl |
| `?` or `F1` | Show or hide keyboard shortcuts |
| `Escape` | Close shortcuts overlay |
| `Q` or `Ctrl+W` | Quit window and release its Owl session |
