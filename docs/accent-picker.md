# Lark — Accent Picker

Open **Lark — Accent Picker** from the launcher or run `westfarthing --accents`.
Search a base letter such as `e`, an accent such as `acute`, an actual character
such as `é`, or a Unicode identifier such as `U+00E9`. A single Latin letter
filters by base letter; searches are case-insensitive and normalize decomposed
accent input. The initial catalog contains precomposed Latin letters with common
marks, plus ligatures and letters such as æ, œ, ø, ł, ð, þ and ß.

Select a row, then press Enter or choose **Copy character**. Double-clicking a row
also copies it. Paste the result into your application normally. Searching,
selection and favoriting do not change the clipboard. A failed or cancelled copy
is reported and does not add a recent character.

| Shortcut | Action |
| --- | --- |
| Up / Down | Select the previous / next character |
| Enter | Copy the selected character |
| Ctrl+D | Add or remove the selected favorite |
| Ctrl+F | Focus search |
| Ctrl+W / Escape | Close (requests cancellation if copying) |
| F1 | Show help and Compose guidance |

Use **All characters**, **Favorites** and **Recent** to switch lists. Recent keeps
up to 32 distinct successfully copied characters, newest first. Favorites are
separate. **Clear recent** asks for confirmation and preserves favorites and the
clipboard. **Reload saved lists** picks up edits from another Lark window.

State is stored atomically in `~/.local/share/westfarthing/lark/state.json` with a
write lock and bounded reads. Malformed or symlinked state is left unchanged and
reported. A successful copy with a failed history save is reported distinctly.
Copy uses the existing `wl-copy` provider, sends only the selected UTF-8 character
on standard input, and has a ten-second timeout.

## Compose guidance

Omarchy's default `omarchy:shift_caps_compose` option assigns **Shift+Caps Lock**
to Compose. When that option is enabled, release those keys and then enter a
sequence, for example:

- Compose, `'`, `e` → **é**
- Compose, `"`, `u` → **ü**
- Compose, `o`, `e` → **œ**

Lark reads hints from the installed
`/usr/share/X11/locale/en_US.UTF-8/Compose` reference table. It does not execute
includes, change Compose settings or promise that a custom table, locale or every
application uses those sequences. Missing hints are shown explicitly. Wren's
Caps Lock presets can replace Omarchy's Compose option.

Read-only command-line search is available without a display or clipboard write:

```sh
westfarthing accents --json --query e
westfarthing accents --json --query U+00E9
```

## Scope and validation

This is the first Quick Accent slice: searchable copying plus Compose guidance.
Direct insertion into the previous application, a global hold-key menu,
non-Latin character sets, stacked combining marks and configurable language
collections remain on the roadmap. Lark does not install a global keybinding or
change keyboard configuration.

Tests cover normalization, base/keyword/codepoint searches, bounded reference
parsing, concurrent favorites, corrupt-state preservation, UTF-8 clipboard input,
recent ordering, failed/cancelled copying, storage failures and actual QML keyboard
navigation. Clipboard tests use an isolated helper and never replace the user's
clipboard. The installed reference table is checked through the headless command;
dark, light, Danish and Arabic windows are inspected before installation.
