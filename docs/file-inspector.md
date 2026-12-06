# Mablung — File Inspector

Search **Mablung**, **File Inspector**, or **File Locksmith** in the app launcher,
or choose Mablung from Westfarthing's tray. Select one local file or folder, or
drop a path onto the window. Inspection starts automatically. Select a process
to see its references. **F5 / Refresh** replaces the snapshot; **Ctrl+O** selects
a file, **F1** opens help, and **Escape** cancels a scan or closes the idle window.
For multiple dropped paths, only the first is inspected.

This is a read-only file-to-process inspector. It never sends process signals,
releases locks, modifies the selected path, or requests elevated access. Open
references do not prove a file is locked: Linux commonly permits renaming and
deleting open files. The first slice does not interpret advisory lock ranges,
identify a particular lock owner from `/proc/locks`, or terminate processes.

## What is inspected

The scanner reads visible numeric process directories in `/proc`:

- `fd/`: open file descriptors; results show the descriptor number.
- `cwd`: a process's current working directory.
- `exe`: its executable image.
- `maps`: memory-mapped files, including mappings whose descriptor has closed.

File matches use device and inode, so an open hard-link alias matches the selected
file. A selected symlink resolves to its target. Folder matches include the folder
itself by identity and references whose paths are beneath its canonical path.
Descendant path matching is limited to processes in the same mount namespace.
Folder scans do not crawl the tree, so hard-link aliases outside the selected
folder and references exposed at other bind-mount paths may be missed. Cross-mount
namespace processes are reported as incomplete, rather than treating their paths
as paths in the user's namespace. Exact identity matches can still be reported.

Each process shows PID, kernel process name, real UID and resolved account name,
and reference types/paths. If status is unreadable, UID falls back to the proc
directory owner and the process is marked incomplete. Command-line arguments and environment variables are
not collected. The scanner checks process start time before and after reading to
reject exited/reused PIDs, and rechecks a descriptor's identity around its link
read. It also verifies that the selected path still identifies the same object
at the end. These checks reduce races; inspection is not an atomic system snapshot.

## Reading a snapshot

The timestamp is the scan completion time. A process may close a file or exit
immediately afterward; refresh before acting on the result. No live monitoring is
implied. An empty result means only that no matches were observed in accessible
information during that scan.

**Unavailable or incomplete** counts processes with unreadable, truncated, or
malformed information, and mount namespaces excluded from descendant matching.
**Changed or exited** counts process identities that could not be retained during
inspection. Other users' processes may be partially or wholly inaccessible.
`hidepid`, containers, and other kernel policies may hide entire processes; those
cannot be counted. Kernel threads may have no executable or working directory.

Cancellation retains explicitly marked partial results. To close while scanning,
request cancellation, then close once the worker finishes. Individual kernel
filesystem reads may delay cancellation; no hard timeout is promised.

Work is bounded to 100,000 process directories, 200,000 file handles overall,
4,096 handles per process, 2,000 matching processes, 64 references per process,
and 4 MiB per process's memory-map read. Cap hits are shown as partial or incomplete
results. Repeated identical mappings are grouped into one reference. Procfs's
` (deleted)` suffix is retained for display; folder matching strips that suffix.
Path strings from procfs can be ambiguous for unusual filenames or changed mounts.

## Headless use

```sh
westfarthing inspect --json -- /path/to/file
westfarthing inspect -- /path/to/folder
```

Both print JSON without requiring a display. Fields include `target`, `directory`,
`timestamp`, `scanned`, `unavailable`, `changed`, `limited`, `cancelled`, `error`,
and `processes`. Each matching process includes `pid`, `name`, `uid`, `owner`,
`startTime`, `partial`, and `uses` (kind, path, handle). A nonempty `error` returns
exit status 1; partial scans are otherwise successful, so automation must check
the completeness fields. GUI use: `westfarthing --inspect /path/to/file`.
