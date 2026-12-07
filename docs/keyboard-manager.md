# Wren — Keyboard Manager

Open **Wren — Keyboard Manager** in the launcher or run `westfarthing --keyboard`.
Wren reads the active Hyprland XKB configuration and edits layouts, variants,
options, keyboard model/rules and repeat timing. Caps Lock presets offer normal
Caps Lock, Escape, Ctrl, or a Ctrl/Caps swap. These presets remove existing Caps
Lock options, including Omarchy's Shift+Caps Compose option, while preserving
unrelated options.

Give a draft a name and choose **Save new copy** to retain a profile without
applying it. Choose a saved profile and **Load profile** to edit or test it.
Unsaved changes require confirmation before loading another profile, reading
current settings or closing.

1. Choose **Review keyboard test** (Ctrl+Enter). Wren compiles the proposed keymap
   with `xkbcli`, rejects compiler diagnostics including silently ignored options,
   checks existing Hyprland errors, and displays the changes.
2. Confirm to start a **30-second runtime test**. Type in the test field and check
   shortcuts. `input.lua` is still untouched.
3. Choose **Keep** to save, or **Revert** to restore the previous runtime settings.
   Timeout also reverts. Closing during a test requests revert first.

Keep updates only a marked Wren block in `~/.config/hypr/input.lua`, preserving
other bytes. It saves a recovery record first, reloads Hyprland and checks both
configuration errors and the resulting global settings. A failed save/reload
attempts rollback. Concurrent Wren tests are blocked; external setting or file
changes require a fresh review instead of overwriting them.

**Review restore** offers the file and settings from the last successful change,
through the same temporary test and Keep flow. It requires the current file to
match the saved result. Profiles and recovery live in
`~/.local/share/westfarthing/wren/`; one previous save is retained.

Ctrl+R reads current settings, Ctrl+W closes, and F1 opens help. A profile can be
validated without changing the keyboard:

```sh
westfarthing keyboard-check --json -- /path/to/profile.json
```

## Scope and recovery

Wren needs current Hyprland and `xkbcli` (provided by Arch's `libxkbcommon`). It
requires a regular, readable UTF-8 `input.lua` of at most 256 KiB and preserves
symlinked configurations by declining to edit them. A custom configuration must
load this file for a permanent save to take effect.

This first Keyboard Manager slice edits global desktop XKB settings. Arbitrary
key-to-key/shortcut remapping, app-specific mappings, per-device settings and
console/login keyboard configuration remain planned. Device-specific overrides
can take precedence. Omarchy normally keeps a Latin layout first for its shortcut
bindings; retain that ordering when adding non-Latin layouts and test shortcuts
before choosing Keep.

If the process crashes during a runtime test, the persistent file is unchanged;
`hyprctl reload` restores the saved configuration. If recovery after a permanent
save is incomplete, the UI reports it and retains `previous.json`. Do not assume
a successful rollback when that message is shown.

Tests use fake providers and temporary files for timed revert, Keep/restore,
external edits, concurrent trials, compiler diagnostics, failed reload rollback,
profile copies and real QML editing/confirmation. Native `xkbcli` validation is
also checked without changing this machine's keyboard. Actual layout changes and
per-device behavior have not been exercised on the user's keyboard.
