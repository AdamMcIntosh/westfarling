# Gecko — Environment Profiles

Open **Gecko — Environment Profiles** from the app launcher or run
`westfarthing --environment`. It is also available in a newly started Westfarthing
tray. Gecko creates named sets of environment changes and launches a new process
with the selected settings. Bowerbird remains the tool for desktop settings.

## Create and launch a profile

1. Enter a unique lowercase profile name, such as `project-dev`.
2. Enter an executable name (for example `foot` or `code`) or its absolute path.
   **Use terminal** selects the installed desktop terminal through
   `xdg-terminal-exec`.
3. Optionally choose a working folder. Blank means your home folder.
4. Enter arguments, one literal argument per line. Do not add shell quotes around
   paths containing spaces. Blank argument text means no arguments; otherwise
   each line, including a trailing empty line, is an argument.
5. Enter variable changes, one per line:

   ```text
   APP_MODE=development
   SERVICE_URL=http://localhost:3000
   EMPTY=
   unset DEBUG
   ```

   `NAME=` sets an empty string; `unset NAME` removes a variable from the child
   process. Blank lines are ignored. Names use ASCII letters, digits, and
   underscores and cannot begin with a digit. Duplicate names are rejected.
6. **Save** stores the profile. **Review launch** shows the resolved executable,
   folder, exact arguments as a JSON array, and variables being set/replaced or
   removed. Existing inherited values are not displayed. **OK** starts it;
   **Cancel** does not. You can launch an unsaved draft after reviewing it.

Values are literal. Gecko does not expand `$HOME`, `${PATH}`, `~`, wildcards,
command substitutions, or shell commands. Use full paths in values, including a
complete value when replacing `PATH`. Executable lookup uses the resulting
profile's `PATH`, skipping empty and relative entries. An absolute executable
path also works when `PATH` is removed. Relative executable paths containing `/`
are not accepted.

Gecko inherits its own process environment, then applies the profile to the
new child process. It does not update shell startup files, UWSM, systemd's
activation environment, desktop defaults, or already running processes. It does
not stop launched applications when you close Gecko. Child stdin/stdout/stderr
are disconnected; launch a terminal when you need interactive input or output.
A successful start means the process was created, not that the application
finished loading or accepted its arguments.

Applications that hand off to an existing instance may retain that instance's
environment. Use the application's documented new-instance option when needed.
Terminal wrappers may reuse a server, and shell startup files may replace some
variables. Selecting an independent terminal executable, such as `foot`, makes
that behavior easier to control. Gecko does not override application behavior.

## Save, duplicate, import, export, and delete

Profiles are JSON files under
`$XDG_DATA_HOME/westfarthing/gecko/profiles/` (default
`~/.local/share/westfarthing/gecko/profiles/`). Names have 1–64 lowercase ASCII
letters, digits, or hyphens, starting with a letter or digit. Saves are atomic;
existing files changed by another window or editor must be reloaded before
saving. Files created by Gecko are readable/writable only by their owner.

**Duplicate draft** saves the current draft under another name without replacing
an existing profile. **Import** validates a local JSON file and opens it as an
unsaved draft. It neither executes commands nor overwrites a saved profile.
**Export draft** writes a uniquely named JSON file in the selected folder,
without replacing existing files. Export includes current edits. **Delete**
requires confirmation and removes the loaded saved profile and its draft;
running applications are unaffected.

Profiles and exports contain plain-text values, including any credentials you
enter. They are not a secret store or an encrypted backup. Importing or saving
never runs the profile, but launching executes its chosen program with its
chosen environment, including loader and interpreter settings if supplied.

Schema version 1 requires exactly these fields:

```json
{
  "schema": 1,
  "name": "project-dev",
  "program": "foot",
  "arguments": "",
  "directory": "",
  "variables": "APP_MODE=development\nunset DEBUG"
}
```

Profiles are limited to 64 KiB, 128 variable changes, and 256 argument lines.
Unknown fields, unsupported schemas, malformed variable names, duplicate
variables, and NUL characters are rejected. Saved profile symlinks are refused.
Importing another machine's profile does not install its executable or create its
working folder; launch review checks both locally.

Validate a profile without a display or launching anything:

```sh
westfarthing environment-check --json -- profile.json
```

The command prints `{ "valid": true/false, "error": "..." }`, exits 0 for a
valid format, 1 for invalid/unreadable content, and 2 for a missing or extra positional argument. This is
format validation, not a check that referenced apps or folders exist locally.

## Keyboard shortcuts

| Shortcut | Action |
| --- | --- |
| Ctrl+N | New profile, with draft protection |
| Ctrl+S | Save |
| Ctrl+D | Save a copy |
| Ctrl+Enter | Review launch |
| Ctrl+W / Ctrl+Q | Close, with draft protection |
| F1 / Ctrl+? | Help |
