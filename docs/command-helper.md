# Fox — Command Helper

Fox is Westfarthing's optional terminal helper. It suggests similar installed
command names and Arch repository packages that contain the exact missing command.
It never executes a suggestion, installs a package, refreshes databases, or edits
shell startup files. The name Fox was approved for this tool.

## Use directly

```sh
westfarthing command-not-found -- gti
westfarthing command-not-found -- rg
westfarthing command-not-found --json -- rg
```

Pass one command basename, not a command line, path, or command arguments. The
lookup works without a display server. This terminal-only tool has no tray or
launcher entry. CLI messages are currently English.

Installed-command suggestions use up to five nearby names from executable files
in absolute PATH directories. They account for insertions, deletions, substitutions,
and an adjacent letter swap. Relative/empty PATH entries, aliases, functions, and
shell builtins are not searched. A scan stops at 20,000 entries or 500 ms (filesystem
operations themselves can still block on a slow mount). Suggestions are guesses;
Fox does not automatically retry a command.

## Package lookup

Fox runs `pacman -F --machinereadable -- usr/bin/NAME usr/sbin/NAME`, without a
shell, against the **local files databases**. It shows at most 20 distinct package
owners. It does not search the AUR or other executable directories. Results can
be stale; inspect a package before installing it through your usual package manager.

Missing databases can produce pacman warnings even with a success exit code.
Fox marks those results incomplete. If appropriate, explicitly refresh the files
index in a terminal:

```sh
sudo pacman -Fy
```

This refreshes the files index; it is not `pacman -Sy`. Fox never runs either
refresh command itself. For other warnings, run the displayed `pacman -F` lookup
manually to inspect pacman's diagnostics. See the
[Arch pacman manual](https://man.archlinux.org/man/pacman.8).

Lookup has a three-second process timeout and a 1 MiB output budget. No input
command or its arguments is logged or sent to a network service. Missing pacman,
lookup failures, and incomplete databases still permit installed-name suggestions.

## Enable Bash explicitly

Only **interactive Bash** is supported by the supplied hook. For this terminal:

```bash
# Source build installed with --prefix ~/.local:
source "$HOME/.local/share/westfarthing/shell/fox.bash"
# For a future system package, use this path instead:
# source /usr/share/westfarthing/shell/fox.bash
```

To enable it for future terminals, add the appropriate one of those source lines
to `~/.bashrc`, after your other shell initialization. The installed `westfarthing`
binary must be on PATH. Installation does not enable the hook automatically.

The hook leaves an existing `command_not_found_handle` unchanged, including on
repeat sourcing. If another provider is already active, use Fox directly or
explicitly disable that provider first. It passes **only the unknown name**, not
its arguments, to Fox; all output goes to stderr and the original command's status
remains 127. It does not run in noninteractive scripts. Later shell configuration
can replace the hook, so source ordering matters.

To disable it, remove your source line and open a new terminal. In a terminal
where Fox owns the handler, `unset -f command_not_found_handle` disables it for
that session. Zsh and Fish hooks are not implemented.

## JSON and exit status

JSON contains `command`, `installed`, `suggestions`, `packages` (repository,
package, path), `packageStatus`, `error`, and `scanLimited`. `installed` means the
bounded PATH scan found that name. Package statuses are `ok`, `incomplete`,
`unavailable`, or `error`. Errors are also printed to stderr.

Direct CLI status: 0 means lookup completed (including no matches), 1 means the
package query was incomplete/unavailable/failed, and 2 means invalid input.
`--help` exits 0. The Bash hook always returns 127 regardless of lookup status.

## Development checks

`bin/test` includes fake-pacman integration tests for exact argv, package filtering
and deduplication, no matches, typos, unsafe input, absent tools, database warnings,
process errors, timeout, output limits, and interactive Bash behavior. These tests
never access repository servers, install packages, or edit startup files.
