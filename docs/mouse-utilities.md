# Jerboa — Mouse Utilities

Open **Jerboa — Mouse Utilities** from the launcher or tray, or run
`westfarthing --mouse`.

Jerboa implements the supported Hyprland/Wayland pointer tools and audits all
seven PowerToys Mouse Utilities subfeatures explicitly.

## Mouse Jump and opposite-edge wrap

Jerboa reads live monitor layouts (`hyprctl -j monitors`, accounting for fractional
scaling and odd `90°`/`270°` rotation transforms) and pointer coordinates
(`hyprctl -j cursorpos`), drawing a scaled multi-monitor overview map:

- **Click anywhere on the map** to relocate the pointer immediately via
  `hyprctl dispatch movecursor <x> <y>` (clamped to the nearest valid monitor
  pixel so L-shaped multi-monitor gaps never place the cursor off-screen).
- **Monitor buttons / keys `1`–`9`** warp the pointer to the logical center of
  the chosen monitor.
- **Opposite-edge wrap** (`Wrap left → right`, `Wrap right → left`, and headless
  `--edge left|right|up|down`) traverses across the multi-monitor bounding box.

Headless commands for Hyprland bindings or scripts:

```sh
westfarthing mouse-status --json
westfarthing mouse-jump --monitor DP-1 --json
westfarthing mouse-jump --edge left --json
westfarthing mouse-jump --x 960 --y 540 --json
```

## Find My Mouse (on-demand locator and zoom pulse)

- **Locate pointer** (`Ctrl+L`) refreshes the active monitor and logical
  coordinates, highlights the monitor on Jerboa's map, and pulses Hyprland's
  `cursor:zoom_factor` for 0.9 seconds before automatically restoring your
  previous zoom factor.
- **Reset zoom** (`Ctrl+0`) immediately forces `cursor:zoom_factor` back to
  `1.0×`. Closing Jerboa mid-pulse also restores your saved zoom factor.
- Background shake-to-find polling is omitted to avoid continuous background
  pointer snooping on Wayland.

## Auto Hide Cursor and cursor warp policy

Jerboa manages four Hyprland `cursor` options:

- `inactive_timeout` (`0`–`60` seconds; `0` disables idle hiding)
- `hide_on_key_press` (`true` / `false`; hides while typing and restores on
  pointer motion)
- `no_warps` (`true` / `false`; controls focus-triggered pointer warps)
- `warp_on_change_workspace` (`0` Off, `1` Enabled, `2` Force)

Changes follow Wren's guarded two-step flow:

1. **Test 30 s** applies the draft live via `hyprctl eval` and verifies active
   option values. If unconfirmed, settings revert automatically after 30 seconds
   (or immediately on **Revert** or window close).
2. **Keep** writes a scoped `-- BEGIN WESTFARTHING JERBOA` /
   `-- END WESTFARTHING JERBOA` block in `~/.config/hypr/input.lua` (preserving
   Wren's keyboard block and user Lua statements) and saves a SHA-256 recovery
   record in `$XDG_DATA_HOME/westfarthing/jerboa/recovery.json`.
3. **Restore previous** reverts `input.lua` only when its hash still matches
   what Jerboa wrote, refusing to overwrite external user edits.

## Seven-subfeature capability matrix

| Subfeature | Status | Notes |
| --- | --- | --- |
| **Auto Hide Cursor** | Supported | `cursor:inactive_timeout` and `cursor:hide_on_key_press` with 30 s trial, Keep, and guarded restore. |
| **Mouse Jump** | Supported | Scaled/rotated multi-monitor overview map, click/key relocation, and `westfarthing mouse-jump`. |
| **CursorWrap** | Partial | Configures Hyprland focus/workspace warp policy and explicit `--edge` wrap commands; passive continuous edge wrapping requires a compositor plugin. |
| **Find My Mouse** | Partial | On-demand monitor/coordinate readout and reversible `cursor:zoom_factor` spotlight pulse; no background shake-polling daemon. |
| **Mouse Pointer Crosshairs** | Wayland-restricted | Full-screen pointer-following guides are not built into Hyprland 0.57, and Wayland isolates background clients from global pointer motion. |
| **Mouse Highlighter** | Wayland-restricted | Cross-window click indicators require privileged `/dev/input` capture and a click-through `wlr-layer-shell` daemon. |
| **Mouse Button Lock** | Wayland-restricted | Synthesizing held primary-button drags across Wayland surfaces requires a virtual-pointer daemon. |

| Shortcut | Action |
| --- | --- |
| `1`–`4` | Jump pointer to monitor 1–4 center |
| `Ctrl+L` | Locate pointer (zoom pulse) |
| `Ctrl+0` | Reset compositor zoom to 1.0× |
| `Ctrl+R` | Refresh monitor and cursor state |
| `F1` | Show help |
| `Ctrl+W` or `Escape` | Close Jerboa |
