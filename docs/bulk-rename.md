# Otter — Bulk Rename

![Otter rename preview](rename.png)

Open **Otter — Bulk Rename** from the launcher, bar widget, or tray, or run:

```sh
westfarthing --rename
westfarthing --rename /path/to/photo-01.jpg /path/to/photo-02.jpg
```

## Renaming workflow

1. Select local regular files through the desktop portal, drop files onto the
   window, or pass paths on the command line (or via the optional
   [Strata selection action](strata-integration.md)).
2. Enter literal **Find** and **Replace with** text, or enable **Regular
   expression** (`\1`, `\2`, … refer to captured groups). Matching is
   case-sensitive by default (**Match case**). The final extension is preserved
   unless **Include extension** is active (`photo.tar.gz` preserves `.gz`).
3. Click **Preview** (`Ctrl+Enter`) to inspect full before/after paths and any
   name collisions or errors, then click **Apply rename…** and confirm.

## Safety, staging, and undo recovery

- **No overwrites:** Files remain in their existing folders. Otter validates
  against invalid names, duplicate destinations, existing target files, and
  external modifications since the preview. Swaps (`a ↔ b`) and rename chains
  use temporary `.westfarthing-*` staging names so destination files are never
  overwritten.
- **Persistent undo journal:** One completed or interrupted batch is recorded in
  `$XDG_DATA_HOME/westfarthing/rename/journal.json` (protected by an exclusive
  lock). **Undo / Recover…** (`Ctrl+Z`) restores original names across restarts.
  If a file was modified, moved, or replaced externally, recovery halts and
  retains the journal record for manual inspection. **Forget undo…** clears a
  completed batch record once you no longer need undo.
- **Scope:** Local regular files only; directories, symlinks, hard-linked files,
  and multi-level redo are outside this slice.

## Headless preview

Preview a rename plan from a terminal without a display (JSON on stdout, exit
`0` when valid):

```sh
westfarthing rename-preview --find photo --replace shire -- /path/to/photo-01.jpg
westfarthing rename-preview --regex --find '^(.+)-([0-9]+)$' --replace '\2-\1' -- /path/to/photo-01.jpg
```

Additional flags: `--ignore-case` and `--include-extension`. The CLI only
previews and never renames files on disk.

| Shortcut | Action |
| --- | --- |
| `Ctrl+O` | Select files |
| `Ctrl+Enter` | Preview rename plan |
| `Ctrl+Z` | Confirm undo / recovery |
| `F1` or `Ctrl+?` | Show or hide keyboard shortcuts |
| `Ctrl+W` | Close Otter |
