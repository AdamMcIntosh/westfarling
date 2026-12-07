# Badger — Hosts Editor

Open **Badger — Hosts Editor** in the launcher or run `westfarthing --hosts`.
The editor loads `/etc/hosts`, supports IPv4/IPv6 addresses, canonical names,
aliases, comments and disabled lines, and shows a before/after diff before saving.
The [Linux hosts manual](https://man7.org/linux/man-pages/man5/hosts.5.html)
describes the file's role and format. Applications may cache its mappings;
Badger does not flush DNS caches or restart applications.

Edit the text, choose **Review save**, then **Save**. The desktop authentication
agent asks for administrator authorization. Cancel leaves your draft intact.
Ctrl+S opens review, Ctrl+R reloads with draft protection, Ctrl+Z / Ctrl+Shift+Z
undo/redo typing, Ctrl+W / Ctrl+Q close, and F1 / Ctrl+? show help.

## Validation and preservation

Badger accepts strict dotted IPv4 and IPv6 addresses. Hostname labels contain
ASCII letters, digits and hyphens; labels cannot start or end with a hyphen.
International hostnames must use their ASCII/Punycode spelling. A trailing dot
is accepted. Underscores, missing names, invalid addresses, NUL/other control
characters, and malformed UTF-8 are rejected. Repeated identical mappings and
missing standard localhost loopback mappings appear as review warnings.

Files are limited to 1 MiB and lines to 8,192 characters. Comments, aliases,
spacing, blank lines and the presence/absence of the final newline are retained.
Uniform LF or CRLF endings are preserved; mixed endings require an external
editor. The editor reads raw Qt document text so nonbreaking spaces in comments
are not silently converted to spaces.

The original must be a regular root-owned file, not a symbolic link or hard
link. A SHA-256 fingerprint is checked during review and again by the save
helper. A changed file requires reload and a fresh review. Replacement preserves
owner, group, mode and extended attributes (including ACLs where present).
Metadata-copy failure aborts the operation. A same-directory temporary file is
flushed and atomically renamed, then its directory is synchronized. Filesystems
that cannot atomically replace `/etc/hosts`, such as a bind-mounted container
file, are reported as unsupported instead of rewriting the original in place.

## Privilege boundary and backups

The GUI never runs as root. `westfarthing-hosts-save` is a separate Qt Core
executable under `<prefix>/libexec/`, installed by CMake. It accepts only
`--apply`, requires effective UID 0, reads a bounded JSON request from stdin,
and always targets `/etc/hosts`. The request contains only the expected hash
and replacement text. It cannot take arbitrary file paths or run commands.
`pkexec` performs normal administrator authentication; no passwordless policy is
installed. A local `~/.local` build uses its local helper after that explicit
administrator authentication. Treat the installed executable as trusted code,
as with any program you authorize to run as administrator.

Before each replacement, the helper creates a unique, root-only, synchronized
backup under `/var/lib/westfarthing/hosts/`. It never rotates or deletes backups.
A lock serializes Badger saves. Other editors do not honor that lock; fingerprint
and metadata checks detect external edits up to the final replacement check,
but do not provide a global lock against arbitrary concurrent privileged writers.
Avoid editing `/etc/hosts` in two tools at the same time.

**Restore previous** reviews the previous content and uses the same authenticated
save path, making another backup. It is enabled from this user's last saved
restore point and refuses to replace unexpected current content. Restoring does
not remove backups. User restore records live under
`$XDG_DATA_HOME/westfarthing/badger/` (default `~/.local/share/westfarthing/badger/`)
with owner-only file permissions. A pending record is reconciled after a crash:
when the recorded replacement is on disk it becomes the restore point; when the
old content is still on disk it is discarded. A failed save with unmatched
content archives its record as `unmatched-*.json`; reload before further edits.
An unresolved crash record blocks another save rather than guessing which
external change to undo. Root backups remain available for manual recovery.

Cancelling during authentication normally prevents a save. If replacement
already happened, Badger reloads the actual saved content and retains its
restore record. Authentication times out after two minutes. An original with
invalid hosts syntax cannot be restored through the validated GUI; its exact
bytes remain in the root backup for an administrator to recover manually.

## Read-only command and testing

```sh
westfarthing hosts-check --json -- /path/to/hosts
```

This validates a local file without a display, authentication, or writes.
It prints `valid` and `error` JSON fields; exit 0 means valid, 1 means invalid or
unreadable, and 2 means an invalid positional argument count.

Automated tests exercise temporary files, metadata and extended attributes,
backups, stale hashes, link refusal, restore, interrupted records, CRLF
preservation, cancelled saves and the real QML review dialog. They do not
write the machine's `/etc/hosts` or invoke an administrator prompt.
