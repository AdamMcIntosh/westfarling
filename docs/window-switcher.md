# Swift — Window Switcher

Open **Swift — Window Switcher** in the app launcher, or run
`westfarthing --switcher`. Choose an application and click a window to focus it.
Ctrl+N and Ctrl+P select the next or previous row; Enter focuses the selection
and closes Swift. Ctrl+R refreshes, F1 opens help, and Escape closes the window.

The initial application comes from the active window, or the most recently
focused eligible window if opening Swift has already taken focus. The application
selector uses exact, case-sensitive Hyprland `initialClass` values. Different
browser profiles or apps reporting the same class are therefore grouped together.
The **All workspaces**, **Starting workspace** and **Starting monitor** filters
use the window that was active when this Swift session opened. Window locations
are shown before focusing. Switching focus can change the visible workspace;
Swift does not move, resize, pin or close application windows.

Direct commands are available for optional user-managed keybindings:

```sh
westfarthing window-cycle
westfarthing window-cycle --previous
westfarthing window-cycle --scope workspace
westfarthing window-cycle --previous --scope monitor
```

These commands cycle the currently active application's windows and print a JSON
result. Scope defaults to `all`. They use a stable ordering of compositor window
addresses during the session, rather than recent-focus ordering that would toggle
between only two windows. A single eligible window produces a clear error and
leaves focus alone. Global bindings are not installed automatically.

Window events refresh the list without polling. Refresh reconnects a dropped
event socket. Commands are bounded and run off the GUI thread; cancellation and
provider failures remain visible. Before focusing, Swift verifies the selected
window's address, PID, initial class, workspace and monitor. It then checks that
Hyprland actually focused that window. A closing or changed window requires a
fresh selection rather than guessing another target.

## Scope and validation

This first Window Hopper slice supports normal, mapped, ungrouped windows on
numbered workspaces. Hidden windows, special workspaces, grouped windows and
Swift's own process are excluded. Group traversal, configurable application
identity aliases and global shortcut setup remain planned. The current Hyprland
Lua dispatcher is required. XWayland-specific behavior has not yet been validated
on a live fixture.

Tests cover class matching, workspace/monitor filters, forward/backward wrapping,
closed or replaced targets, cancellation, failed verification, event reconnects,
and keyboard interaction in the real QML window. A native smoke test focuses and
cycles two temporary fixture windows, restores prior focus where supported, and
closes the fixtures. Dark/light and Danish/Arabic screenshots are also checked.
