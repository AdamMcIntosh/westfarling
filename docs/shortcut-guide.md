# Meerkat — Shortcut Guide

Open **Meerkat — Shortcut Guide** from the launcher or tray, or run
`westfarthing --shortcuts`.

## Live Hyprland bindings, Grab & Move, and Zoom

Meerkat reads your active Hyprland configuration (`hyprctl binds` and
`hyprctl -j getoption cursor:zoom_factor`) read-only and highlights:

- **Move window drag** (such as `Super + Left mouse drag` for `movewindow`,
  covering PowerToys' Grab And Move inspection without overriding your config).
- **Resize window drag** (such as `Super + Right mouse drag` for `resizewindow`).
- **Compositor zoom** bindings (such as `Super + Ctrl + Z` and
  `Super + Ctrl + Alt + Z`) along with the current `cursor:zoom_factor`.

Search across keys, descriptions, and groups, or filter between **All**,
**Desktop**, **Westfarthing**, and **App manifests**. Choose **Open Omarchy
bindings menu** at any time to launch Omarchy's interactive keybinding launcher
(`omarchy menu keybindings`).

## Optional per-application shortcut manifests

You can place custom JSON cheat sheets in
`$XDG_CONFIG_HOME/westfarthing/shortcuts/*.json` (normally
`~/.config/westfarthing/shortcuts/`):

```json
{
  "app": "Plain",
  "shortcuts": [
    { "keys": "Ctrl+S", "action": "Save file" },
    { "keys": "Ctrl+F", "action": "Find text" }
  ]
}
```

Up to 64 files (128 KiB and 200 shortcuts per file) are loaded read-only.
Invalid files are skipped and reported in the status bar.

## Headless snapshot

Inspect bindings and configured drag/zoom controls without a display:

```sh
westfarthing shortcuts --json
westfarthing shortcuts --query zoom --json
```

## Scope and limitations

- Meerkat is read-only and never rewrites Hyprland configuration files.
- Outside an active Hyprland session, Meerkat still lists Westfarthing commands
  and local app manifests while reporting that live Hyprland bindings are
  unavailable.
- Automatic introspection of arbitrary third-party application menus is not
  performed; per-app entries come from explicit JSON manifests.

| Shortcut | Action |
| --- | --- |
| `Ctrl+F` | Focus search |
| `Ctrl+R` | Refresh bindings and manifests |
| `F1` | Show help |
| `Ctrl+W` or `Escape` | Clear search or close Meerkat |
