# Squirrel — Workspaces

Open **Squirrel — Workspaces** or run `westfarthing --workspaces`.
Squirrel saves groups of installed desktop applications and optional workspace
placements. It uses Omarchy's per-monitor workspace identities and slots 1–10.
This is an app workflow profile, not a desktop session backup.

## Create and use a profile

1. Refresh to discover installed applications, connected monitors and open app
   classes. Name the profile and add up to twelve distinct applications.
2. Leave the target at **Launch or reuse without moving**, or choose a monitor
   and workspace. Placement needs the app's exact initial window class. The
   field starts with `StartupWMClass` if the desktop entry supplies it; otherwise
   use **Use an open app class** after opening the app, or enter its `initialClass`
   from `hyprctl clients -j`. Matching is literal and case-sensitive, not a regex.
3. **Save new copy** writes a new named profile. Saved profiles are never applied
   on login. Duplicate profile names are allowed; each save has a unique filename.
4. **Review launches** identifies every application to launch or reuse. An
   existing matching window is reused, as requested; when several match, the most
   recently focused eligible window is shown by title and address. Confirm to
   send launch requests. No window placement happens at this stage.
5. Once the apps are ready, **Review placement** shows the actual window titles,
   addresses and target monitor/workspace. Confirm to move those windows. New
   windows must not have existed in the pre-launch snapshot. Slow apps can be
   reviewed again later; there is no background polling or automatic movement.
6. **Finish session** abandons pending placement choices and permits editing or
   launching again. It does not close applications or undo earlier moves.

A blank class always requests an application launch and disables matching and
placement. Applications are launched through `gio launch` using their installed
desktop entries, so desktop entry quoting, terminal handling, D-Bus activation,
and existing launcher arguments remain the provider's responsibility. For a
special command or explicit arguments, create a custom launcher in Bowerbird,
then add it to Squirrel. Squirrel does not infer arguments from running processes,
capture open documents, or replay terminal sessions. Reusing an existing window
does not invoke its launcher again or resend its arguments.

## Placement and failures

Squirrel reads `~/.local/state/omarchy/monitors/workspaces` (under the XDG state
location when set) to resolve a physical monitor identity and slot to the current
connector and numeric Hyprland workspace. It never writes that file. If Omarchy's
mapping is unavailable, launching without placement remains available, but no
placement targets are guessed. Missing monitors block the profile's launch review;
choose a connected target or remove its placement requirement. A workspace already
on another monitor must be restored there first; Squirrel will not move an entire
workspace containing unrelated windows.

Before confirmation, the installed launcher fingerprint, selected window's
address/PID/initial class, and target identity are checked again. Placement also
checks the reviewed source workspace, refuses pinned/grouped windows, and verifies
the resulting workspace and monitor. A nonexistent target workspace can be
created by moving the selected window through its destination monitor. This may
briefly retile that monitor. Window movement uses Hyprland's Lua dispatcher API;
this slice targets current Omarchy with Hyprland 0.55 or later, with live validation
on 0.57.2. Older dispatchers and other compositors are not implemented.

Actions are sequential, not transactional. Cancel or failure can leave earlier
apps open and earlier windows moved; the final command may have taken effect.
No apps are killed, no documents are discarded, and no automatic rollback runs.
After a partial placement failure, review again to inspect the current state.
If the compositor cannot confirm a result, Squirrel reports it instead of claiming
success. An external action can still race a compositor command. Window geometry,
monitor scaling, floating/tiling state, and restoration of earlier placements are
not captured by this initial workspace slice; layout work is tracked separately.

Hyprland window/hotplug events invalidate pending reviews. Refresh reconnects a
lost event connection; all actions recheck state even without events. Provider
commands have a 15-second limit and 1-MiB output bound, run off the GUI thread, and
can be cancelled. The window stays open while an operation finishes. Canceling a
`gio launch` request may not prevent an application it has already started.

## Files and validation

Profiles live in `~/.local/share/westfarthing/squirrel/` (or the XDG data location).
Schema 1 stores a name and entries with `desktop`, `class`, and `target`. Window
addresses and process IDs are session-only and are not saved in profiles. The GUI
lists the newest 100 valid profiles, each bounded to 64 KiB. Profiles are new copies;
the GUI does not overwrite or remove existing profile files.

```sh
westfarthing workspace-profile-check --json -- /path/to/profile.json
```

The headless command emits `valid` and `error`, returning 0 for valid structure,
1 for invalid/unreadable input, and 2 for an incorrect argument count. It does not
launch applications or contact Hyprland. Runtime review checks the installed apps
and connected monitors separately.

| Shortcut | Action |
| --- | --- |
| Ctrl+S | Save a new profile copy |
| Ctrl+R | Refresh apps and monitors |
| Ctrl+Return | Review launches or pending placement |
| Ctrl+W / Ctrl+Q | Close (confirm discarding draft/pending choices) |
| F1 / Ctrl+? | Help |

Tests use fake application launches and compositor state to cover matching,
identity changes, delayed windows, launcher edits, missing monitors, rejected
placements, saved profiles, and real QML review/cancellation. An opt-in development
smoke check moves only a temporary window created by its own test process to an
unused workspace on its own monitor, then closes it:

```sh
QT_QPA_PLATFORM=wayland ./build/workspaceprofiles_tests --live-placement-smoke
```

That single-monitor smoke check passed on the local Hyprland session; multi-monitor
placement remains covered by fixtures rather than live hardware. No existing user
windows were moved during validation.
