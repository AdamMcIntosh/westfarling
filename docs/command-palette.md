# Magpie — Command Palette

Open **Magpie — Command Palette** from the launcher or tray, or run
`westfarthing --palette`.

## Shared action registry and desktop integration

Magpie exposes Westfarthing's shared action registry in one keyboard-driven
palette without duplicating Omarchy's application drawer:

- **Tool workspaces**: opens any Westfarthing workspace directly in-process
  when launched from the tray, or as an independent tool process when run
  standalone.
- **Direct actions**: runs Swift forward/backward same-app window cycling,
  Raven's frozen-screen region OCR (`omarchy capture text`), Chameleon's screen
  pixel picker (`hyprpicker -a`), and Moth's immediate scheduled-theme check
  (`westfarthing theme-tick`).
- **Omarchy entry points**: launches Omarchy's native desktop menu
  (`omarchy-menu`), Firefly's app drawer (`omarchy-shell omarchy.dock apps`),
  and Omarchy's interactive keybinding overlay (`omarchy menu keybindings`),
  rather than maintaining a competing desktop application index.

## Built-in quick calculations and color lookups

- **Arithmetic**: enter an expression prefixed with `=` (such as
  `= (1920 * 1080) / 1000`) or containing `+`, `-`, `*`, `/`, `%`, and
  parentheses (such as `256 / 8`) to evaluate locally and copy the result on
  `Enter`.
- **HEX colors**: enter a six-digit HEX value (such as `#38bdf8` or `38bdf8`)
  to preview its RGB and rounded HSL values and copy normalized HEX on `Enter`.

## Favorites, recents, and headless search

Pin or unpin actions with `Ctrl+D`. Favorites and the 25 most recent commands
are saved atomically in `$XDG_DATA_HOME/westfarthing/palette.json` (normally
`~/.local/share/westfarthing/palette.json`) and appear first when the search
field is empty.

Query the action registry or evaluate expressions without a display:

```sh
westfarthing commands --json
westfarthing commands --query dragonfly --json
westfarthing commands --query '= 1920 * 1080' --json
```

## Scope and limitations

- Magpie leaves Owl's keep-awake session untouched when opening or closing
  commands.
- Third-party Command Palette / PowerToys Run plugin SDK compatibility, web
  search, unit conversion beyond arithmetic, and indexing arbitrary files are
  outside this slice.
- No global desktop hotkey is installed automatically; bind
  `westfarthing --palette` in Hyprland or Bowerbird if desired.

| Shortcut | Action |
| --- | --- |
| `Up` / `Down` | Select previous or next command |
| `Enter` | Run selected command or copy instant result |
| `Ctrl+D` | Toggle favorite |
| `Ctrl+F` | Focus search |
| `Ctrl+R` | Refresh readiness and favorites |
| `F1` | Show help |
| `Ctrl+W` or `Escape` | Clear search or close Magpie |
