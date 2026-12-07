# Hermit Crab — Window Layouts

Open **Hermit Crab — Window Layouts** from the launcher or run
`westfarthing --layouts`. It uses Hyprland's current Lua window commands.

Choose a two-column, three-column or four-zone preset, then drag zones to move
them and drag their bottom-right handles to resize them. Numeric percentage
controls provide precise adjustments. Zones may overlap; each layout supports
up to twenty zones. Undo edit reverses changes to the draft. Give the layout a
name and choose **Save new copy**; select a saved layout to load it later.

Select an open window, monitor and zone, then choose **Review placement**
(Ctrl+Enter). The review shows the exact window, workspace and logical-pixel
rectangle. Confirming makes that window floating and positions it within the
monitor's usable area, accounting for scaling, rotation, reserved panels and
the configured gap. Other windows are not selected or rearranged.

**Review restore** offers the state saved before the last placement. Restoration
requires the same compositor session, window and unchanged monitor geometry.
Floating windows recover their position and size; restored tiled windows return
to the compositor's current tiling layout, which determines their geometry.
The single restore record is replaced by the next placement.

Commands run asynchronously with timeouts and cancellation. Window identity and
reviewed geometry are checked again before changes, and the result is verified.
A partial command failure remains visible; use the restore review when available.
Refresh after a display change or when an application opens or closes. Pinned,
fullscreen, grouped, hidden and special-workspace windows are excluded.

Layouts live in `~/.local/share/westfarthing/hermit-crab/` as new JSON files;
`previous.json` stores recovery state. Check a layout without changing windows:

```sh
westfarthing layout-check --json -- /path/to/layout.json
```

F1 opens help; Escape closes dialogs. The canvas keeps physical left/right
coordinates in right-to-left languages.

## Scope and validation

This is the first FancyZones slice. Automatic drag-to-zone overlays, global snap
bindings, multi-window assignments and layout deletion/overwrite UI remain
planned. Saving zones does not install compositor rules or change desktop
keybindings. Minimum window sizes imposed by an application can prevent an exact
placement; the result is reported instead of silently claiming success.

Tests cover scaled/rotated monitor geometry, malformed layouts, saved copies and
undo, stale review rejection, partial failures, placement/restore, and dragging,
resizing and confirmation in the actual QML editor. A native Hyprland smoke test
places and restores only its own temporary window. Dark, light, Danish and Arabic
screenshots are checked before installation.
