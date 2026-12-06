# Chameleon — Color Picker

![Chameleon color history and palette](colors.png)

Open **Chameleon** from the launcher or Westfarthing tray, or run
`westfarthing --colors`. The existing desktop identity stays
`westfarthing-niphredil`, preserving pinned launcher shortcuts.

Choose **Pick screen color** to start Hyprpicker. The workspace hides while you
pick so it does not cover the target. Escape cancels; the workspace returns after
success, cancellation, or failure. A successful pick saves the color to history.
Unlike the earlier `hyprpicker -a` launcher integration, **copying is a separate
action**: click a HEX, RGB, or HSL value to replace the clipboard. You can also
type a six-digit HEX value and press Enter to add it without using Hyprpicker.

History keeps the latest 100 distinct colors, newest first. Picking or adding an
existing color moves it to the front. Selecting a saved swatch shows its values
without reordering history. **Clear history** asks for confirmation and preserves
named palettes.

Create a named palette, then **Add selected** to save the current color. You can
rename palettes, remove selected colors, or delete a palette. Removals require
confirmation. Names must be unique ignoring case, contain 1–64 characters, and
have no control characters. Limits: 32 palettes, 128 distinct colors per palette.

## Formats and providers

Colors are opaque, six-digit HEX values. HEX and integer RGB preserve the selected
8-bit color. HSL rounds hue to whole degrees and saturation/lightness to whole
percentages, so converting it back may differ slightly. Achromatic colors use
hue zero. Copied CSS values use locale-independent numbers.

Hyprpicker is needed only for screen selection; `wl-copy` from `wl-clipboard` is
needed only for copying. History, manual HEX input, and palettes remain usable
without either provider. Picker failure, invalid output, cancellation, and copy
failure are reported without logging provider content. Screen selection times
out after two minutes, copying after ten seconds. Cancelling a copy cannot undo
a clipboard write that already completed.

This slice does not include alpha, color-profile conversion, additional color
spaces, palette import/export UI, or system-wide tracking of colors picked by
other applications. It records only colors picked or added through Chameleon.

## Saved data

Changes save automatically to
`${XDG_DATA_HOME:-~/.local/share}/westfarthing/colors.json` (schema version 1).
The file contains HEX history and named palettes, not screenshots. Changes use a
lock, reload the latest state while holding it, and publish atomically with
`QSaveFile`, preserving existing file permissions. Two Chameleon windows retain
each other's changes; use **Refresh** to update an already-open window. Avoid
editing the JSON manually while Chameleon is saving.

Invalid, oversized, unsupported, unreadable, and non-regular files are reported
and never replaced by an empty history. Saving failures leave the previous file
intact. A picked color remains selected if saving fails, so it can still be
copied; it is not recorded in history until a save succeeds. Concurrent writes
report a retryable error if another window holds the lock.

| Shortcut | Action |
| --- | --- |
| Ctrl+P | Pick a screen color |
| Ctrl+Shift+C | Copy the selected HEX value |
| Ctrl+N | Create a palette |
| F5 | Refresh saved history and palettes |
| Ctrl+W / Ctrl+Q | Close this tool |
| F1 | Help |

## Command line

These commands do not need a display and never touch the clipboard or write
saved colors:

```sh
westfarthing colors --json
westfarthing colors --hex '#7AA2F7' --json
```

The first returns `{ "state": { "version": 1, "history": [...], "palettes": [...] } }`.
The second returns `hex`, `rgb`, and `hsl` strings. Errors return an `error` code
and exit status 1. JSON is the default output, with or without `--json`.
