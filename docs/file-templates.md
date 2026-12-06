# Enerdhil — File Templates

Launch **Enerdhil — File Templates** from app search or the Westfarthing tray.
Select a template, enter the complete output name (including `.txt` or `.md` for
files), and select an existing local destination folder. **Preview** shows the
output paths and text. Select a path to inspect its contents, then **Create…**
and confirm. Nothing is written to the destination until creation is confirmed.

Shortcuts: **Ctrl+Enter** previews, **Ctrl+S** opens confirmation, **F1** opens
help, and **Escape** dismisses a dialog or closes the idle window. While working,
Cancel (or closing the window) requests cancellation; close again when finished.

Built-in templates provide a text document, Markdown document, empty folder, and
project folder containing `README.md`, `docs/`, and `src/`. Template names follow
the desktop language. Document contents are template data and are not translated.

## Custom templates

Choose **Custom templates…** to open
`$XDG_DATA_HOME/westfarthing/templates` (normally
`~/.local/share/westfarthing/templates`). Save a UTF-8 `.json` file there, then
choose **Reload**. Invalid JSON files are reported without hiding valid templates.
Names for custom templates are shown exactly as authored.

A single-file template:

```json
{
  "name": "Meeting notes",
  "template": {
    "kind": "file",
    "content": "# {{name}}\n\nDate: {{date}}\n\n## Notes\n\n## Actions\n"
  }
}
```

A folder template:

```json
{
  "name": "Writing project",
  "template": {
    "kind": "folder",
    "entries": [
      { "path": "README.md", "kind": "file", "content": "# {{name}}\n\nStarted {{date}}.\n" },
      { "path": "drafts/{{date}}.md", "kind": "file", "content": "# First draft\n" },
      { "path": "research", "kind": "folder" }
    ]
  }
}
```

Each template produces exactly one new top-level file or folder, named by the
user. Folder entry paths are relative to that new folder; intermediate directories
are created automatically. `kind` is `file` or `folder`; files require string
`content`, and the top-level folder requires an `entries` array (which may be empty).

`{{name}}` expands to the full output name. `{{date}}` expands to the local date
when Preview is pressed, in `YYYY-MM-DD` format. These are the only placeholders;
substitution applies to entry paths and contents, once. The preview freezes the
rendered data, so later edits to a template do not change what confirmation creates.
Changing the selected template, output name, or destination requires a new preview.

## Boundaries and failure behavior

- Existing output names, including dangling symbolic links, are never replaced.
  A collision introduced after preview also fails safely; choose another name.
- Absolute paths, traversal (`..`), empty path components, duplicate paths, and
  files used as parent folders are rejected. No symlinks or special files are created.
- Templates are text data. Commands, scripts, hooks, and environment expansion
  are not executed. Output files have mode `0600` and folders `0700`.
- At most 64 custom manifests are loaded, each up to 1 MiB. Each output has at
  most 256 explicit entries, 32 levels of nesting, and 4 MiB of text.
- Work runs in a background thread. A private `.westfarthing-template-*` staging
  directory is built in the destination, then the new root is published using
  Linux `renameat2(RENAME_NOREPLACE)`. Unsupported filesystems fail without a
  less-safe overwrite fallback. Cancellation before publication removes staging;
  once publication succeeds, the result is complete and remains in place.
- A destination folder replaced after preview is rejected. The destination is
  pinned with a directory descriptor during creation; child paths are opened
  relative to that descriptor without following symlinks.
- Normal failure/cancellation cleans staging. A forced process kill or power loss
  can leave a hidden staging directory; this first version does not promise crash
  recovery or durable transactions across power failures. Inspect any such folder
  before deleting it. There is no undo; ordinary file-manager deletion is available.

Binary templates, arbitrary variables, template editing in the app, automatic
extension selection, and file-manager context menus are outside this first slice.
