# Porcupine — Window Pinning

Open **Porcupine — Window Pinning** from the launcher or run
`westfarthing --pinning`. Select a window, then choose **Review pin** (Ctrl+P)
or **Review unpin** (Ctrl+U). Nothing changes until the review is confirmed.

Pinning uses Hyprland's float-and-pin behavior: the window becomes floating and
stays visible across workspaces on its monitor. It is **not** a guarantee that a
window stays above every other window within only one workspace. Unpinning leaves
it floating on that monitor's current workspace. The review explains this before
applying it.

Each confirmed change saves the selected window's previous state, replacing the
last restore record. **Review restore** (Ctrl+Z) offers that state again: floating
windows recover their geometry and pin state; tiled windows return to the
compositor's current tiling layout. Restore requires the same window and
compositor session, unchanged monitor geometry, and an original workspace that
has not moved to another monitor. Restoring an originally pinned window makes it
visible across workspaces again; its workspace follows the monitor's active one.

Ctrl+R refreshes the list, F1 opens help, and Ctrl+W or Escape closes the window.
While a command runs, Cancel operation requests cancellation. A failure may leave
part of a change applied; the saved recovery record remains available for review.
Recovery state is written atomically before any compositor change under
`~/.local/share/westfarthing/porcupine/previous.json`.

Window identity, geometry, monitor and active workspace are checked again after
review, and the resulting pin/floating state is verified. Fullscreen, grouped,
hidden and special-workspace windows are excluded. Refresh the list after other
apps open, close or change state. No permanent compositor rules or keybindings
are installed.

## Scope and validation

This is the first Always On Top integration slice. Same-workspace-only topmost
behavior, persistent per-app rules, event-driven list updates and a multi-window
recovery history remain planned. Recovery currently retains one prior operation.

Tests cover pin/unpin and restore, changed identities/workspaces, externally
edited recovery records, partial failures, expired sessions and actual QML
confirmation/cancellation. A live Hyprland test pins and restores only its own
temporary window. Dark/light, Danish and Arabic views are inspected before install.
