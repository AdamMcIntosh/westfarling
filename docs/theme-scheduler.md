# Moth — Theme Scheduler

Open **Moth — Theme Scheduler** or run `westfarthing --theme-scheduler`.
Choose installed light and dark themes and their daily switch times, enable
automatic switching, then **Review schedule → Save**. Times use `HH:mm` on the
24-hour clock in the desktop's local timezone. Overnight schedules work too.
Moth does not infer a theme's brightness; choose the pair you want.

Installation does not enable a schedule. Saving an enabled schedule applies the
appropriate theme immediately through `omarchy theme set`, then schedules later
switches. **Pause for one hour** keeps the current theme through the pause;
review and save the pause to activate it. **Resume schedule** clears that pause
and reviews an immediate return to the scheduled theme. Disabling automatic
switching and saving stops the timer without changing the current theme.

Bowerbird edits themes and desktop settings. Moth only schedules theme selection.
It does not reinstall themes, alter stock palettes, or implement sunrise/sunset
or location-based switching. Theme hooks and app retinting are Omarchy's own
behavior; Moth cannot guarantee every application changes appearance.

## Background operation

Moth uses a per-user systemd calendar timer, not a permanent Westfarthing process
or a polling loop. The timer starts with `graphical-session.target`, stops with
the graphical session, and checks the schedule shortly after activation. Missed
calendar events are handled on resume and timer activation; clock/timezone
changes trigger reevaluation. It does not wake a sleeping computer.

At each event, Moth calculates the currently appropriate theme, rather than
replaying every missed switch. It avoids reapplying an already active theme.
A pause adds one calendar event at its expiration. Daylight-saving ambiguities
and nonexistent local times follow systemd's calendar semantics; a skipped
switch is reevaluated at the next timer event. The schedule is not a promise of
precise-to-the-second execution during login, sleep or a busy system.

These behaviors follow the
[systemd timer interface](https://www.freedesktop.org/software/systemd/man/latest/systemd.timer.html).
Manual theme selections remain until the next scheduled, resume, clock-change,
or timezone-change event unless the schedule is paused or disabled. Other theme
schedulers can conflict; disable them before using Moth.

## Storage, failures, and recovery

Settings and the most recent execution status live under
`$XDG_DATA_HOME/westfarthing/moth/` (default
`~/.local/share/westfarthing/moth/`). Files are bounded JSON with schema validation.
The GUI watches status changes rather than polling. Status text reflects the
language used when the scheduled process ran.

Generated units live under `$XDG_CONFIG_HOME/systemd/user/` (default
`~/.config/systemd/user/`):

- `westfarthing-moth.timer`
- `westfarthing-moth.service`

They are marked as managed by Moth. Save refuses unrelated files or symlinks at
those names. Moth owns these two unit files; use its GUI instead of editing them.
It does not manage external unit drop-ins. Saving detects external changes to
its JSON settings and requires reload. The timer stores the absolute path of the
Westfarthing binary used to save it. If you move from a local build to a system
package, open that installed build and save the schedule again.

Before changing units, Moth writes `previous.json`, containing the previous
settings and unit contents encoded as Base64. If setup fails, it attempts to
restore those files and the timer's previous enabled/running state, and reports
whether recovery succeeded. An interrupted process or failed rollback may
require manual repair from this snapshot. A successfully applied theme is not
rolled back when a later command fails. If the initial theme switch fails, the
saved schedule remains installed and the error is shown explicitly.

Missing themes and failed switches are recorded in `status.json` and the systemd
user journal. Refresh the GUI with **Reload** to inspect current state. To inspect
or stop the timer directly:

```sh
systemctl --user status westfarthing-moth.timer westfarthing-moth.service
journalctl --user -u westfarthing-moth.service
systemctl --user disable --now westfarthing-moth.timer
```

Stopping the timer externally leaves the saved configuration intact. Saving it
as enabled in Moth enables it again. To remove the integration, disable it first,
remove its two generated unit files and the Moth data folder, then run
`systemctl --user daemon-reload`.

## Commands and shortcuts

```sh
# Validate JSON without applying a theme or requiring a display:
westfarthing theme-schedule-check --json -- settings.json

# Evaluate and apply the saved schedule now (this can change the desktop theme):
westfarthing theme-tick
```

Both print JSON and return 0 on success, 1 on invalid settings or operation
failure, and 2 for invalid positional argument counts. `theme-tick` returns
success without changing themes when no schedule exists, it is disabled, or its
pause has not expired.

| Shortcut | Action |
| --- | --- |
| Ctrl+S | Review schedule |
| Ctrl+R | Reload, with draft protection |
| Ctrl+W / Ctrl+Q | Close, with draft protection |
| F1 / Ctrl+? | Help |

Tests use temporary directories and fake systemd/theme commands to exercise
boundary times, overnight periods, pauses, missing themes, conflict detection,
setup rollback, and the real QML confirmation flow. They never enable a live
timer or change the user's theme.
