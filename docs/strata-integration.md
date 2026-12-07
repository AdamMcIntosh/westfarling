# Strata integration

Status: development work on `dev`, not included in Westfarthing 0.2.0.

Strata is the chosen file manager for Westfarthing's explicit browsing actions.
Sushi is Lynx's independent preview provider. This integration does not replace
the desktop's default file manager, file associations, keyboard shortcuts, or
file-selection portal. Existing tools still use the desktop portal for their
file/folder dialogs; choosing Strata for Westfarthing has not replaced those dialogs.

## Implemented

- Lynx accepts local paths, dropped files, and `westfarthing --preview -- FILE…`.
- Sushi previews the selection and sends arrow-navigation events to Lynx.
- Lynx's **Browse in Strata** opens home or reveals the selected file.
- Installation ships five Strata action templates under
  `share/westfarthing/strata/westfarthing-*/action.toml`. Importing or copying
  it is a separate user setup step; installing Westfarthing does not modify
  Strata's configuration automatically.
- The development machine has Sushi 51.2, Strata 1.2.2, and all five actions
  installed. This local setup is not an Omarchy package publication.

See the [Lynx guide](quick-preview.md) for setup, controls, and shared-service limits.
The original four actions were launched from Strata’s real selection menu with temporary
fixtures. Closing each tool completed its Strata job; opening Otter/Pufferfish
did not apply any file changes.

## Selection actions

| Tool | Strata entry point | Behavior and limits |
| --- | --- | --- |
| Otter | 1–500 local files → Bulk Rename | Opens rename settings; preview and confirmation are still required. Symlinks and hard-linked files are rejected by Otter. |
| Pufferfish | 1–500 PNG/JPG/JPEG/BMP files → Image Resizer | Opens resize settings; output folder, preview, and confirmation are still required. The backend validates actual image contents and rejects animation/symlinks. |
| Falcon | One local file or folder → File Inspector | Starts read-only inspection; hidden for multiple selections. Also offered for a folder background. |
| Beaver | One local folder → File Templates | Preselects that destination; template, output name, preview, and confirmation are still required. Also offered for a folder background. |
| Lynx | 1–200 local files → Quick Preview | Opens a Sushi preview; keeps one active Lynx navigation session. |

These actions are included in source builds on `dev`. Beaver accepts an optional
single destination via `westfarthing --templates -- /path/to/folder`. Without it,
the existing destination picker remains available. Invalid/nonexistent folders
are rejected at preview; no creation occurs just by opening the tool.

Beaver's real Strata action was checked with a folder containing spaces, Unicode,
`$()`, and a semicolon: the path arrived as one literal argument, the destination
was preselected, and the directory stayed empty. Its window test covers preview,
cancelled confirmation, and confirmed creation with a preselected destination.
Closing the window finishes the Strata job.

Acceptance checklist:

- [x] Verify Lynx's installed action appears for supported selections, opens the
  intended files, and finishes cleanly when its controller closes.
- [x] Add and verify Otter, Pufferfish, and Falcon action templates with accurate
  file/folder filters and selection limits.
- [x] Pass paths as separate arguments; test spaces, Unicode, leading hyphens,
  and shell metacharacters without evaluating them.
- [x] Verify folder-background and mixed image/text filtering, and 500/501-file
  boundaries in Strata. Retain backend tests for invalid inputs, missing preview
  providers, cancellation, and competing Lynx sessions.
- [x] Preserve existing custom actions during setup. Document installation,
  updates, removal, and any necessary Strata reload.
- [x] Test the interactive Strata menu and lifecycle with temporary fixture files,
  in addition to isolated backend tests.

## Setup, updates, and removal

After `cmake --install build --prefix ~/.local`, import the desired action folders
from `~/.local/share/westfarthing/strata/` in **Strata → Settings → Actions**.
For system installs the source directory is `/usr/share/westfarthing/strata/`.
Alternatively, copy each `westfarthing-<animal>/action.toml` into
`$XDG_CONFIG_HOME/strata/actions/` (`~/.config/strata/actions/` by default), keeping
the action directory 0700 and its file 0600. `westfarthing` must be on Strata’s PATH.

Check for an existing action with that ID before copying. Do not overwrite it:
compare the shipped template with your version and apply only the changes you
want. Installing a new Westfarthing build updates the shipped templates, not
your active custom actions. Reopen **Settings → Actions** after changing files;
if the old menu remains, close and reopen Strata. Verification used a fresh Strata
process, so automatic reload of externally edited definitions is not assumed.

To disable or remove an action, use **Settings → Actions**. Manual removal should
delete only that action’s `action.toml`, then its directory if empty; leave other
actions intact. Disabling an action does not cancel an already-running tool.

Strata tracks the launched controller as a job until its window closes. Otter and
Pufferfish may open independent windows on repeated launches; they do not provide
a single shared draft. Lynx permits only one active navigation session. Close a
tool normally to finish its job; Strata’s job-cancel control terminates the action
process and should not be used while a rename/export is in progress. Reopening
Otter retains its existing recovery workflow if an operation was interrupted.

Filters apply to the entire selection: mixed folders/files hide the file-only
actions, and one unsupported image extension hides Pufferfish. Extension matching
is only a menu filter, not proof that an image is valid. Renaming/resizing never
starts from the menu itself. Falcon and Lynx start their read-only work directly.
Interactive verification covered single images, mixed image/text batches, folder
backgrounds, and 500/501-file boundaries. Backend tests cover invalid inputs and
operation failures; every combination has not been exercised through Strata’s UI.
All 74 automated tests passed after adding these templates.

## Preview and thumbnail coverage

The [2026-12-06 format audit](preview-audit.md) records Strata previews and
thumbnails separately from Sushi previews across 25 synthetic fixtures. Common
images, PDF, text, HTML, ODT, and Writer-exported DOCX displayed. Installing
GStreamer good plugins and libav fixed Sushi's media previews. Markdown renders
in Strata but remains source in Sushi; a minimal hand-built DOCX failed in Strata
while the Writer-exported document succeeded.

The extended audit adds spreadsheet/slide fixtures, both PDF pages, and visible
video playback. Slides lack inline previews in Strata but work through Lynx.
Seeking, audible output, and broad Office fidelity remain unverified. Extend representative
fixtures before building add-ons; use supported extension interfaces only. Keep
Strata's own Space preview and avoid private decoder APIs.

## Contributor validation

Use `bin/test` for automated checks: it uses a private D-Bus session, fake
providers, offscreen rendering, and clears `QT_QPA_PLATFORMTHEME`. Keep that
isolation when invoking individual tests directly.

A live graphical smoke test on this development machine activated an additional
Hyprland portal inside `dbus-run-session`; that helper crashed during session
shutdown. The normal desktop portal and Owl remained active. A follow-up test
with `QT_QPA_PLATFORMTHEME=` cleared passed without portal activation. Avoid
starting a second live desktop portal just to isolate a provider test; separate
fake-provider tests from controlled live checks and inspect service ownership
before closing a shared provider.

Work stays on `dev` without PRs under the current project workflow. Development
commits do not automatically update installed binaries, Omarchy packages, or a
shell plugin. See the [README](../README.md#omarchy-desktop-integration) for those
separate installation paths.
