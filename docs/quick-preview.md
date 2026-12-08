# Lynx — Quick Preview

Lynx previews up to 200 readable local files through Sushi. Strata is its primary
browsing provider when installed, falling back automatically to Omarchy's default
file manager **Folio** (`folio`) when `strata` is not on `PATH`. Neither tool
changes your default file manager, file associations, or file-selection portal.
The optional Strata custom-action setup is documented in the
[Strata integration guide](strata-integration.md).

Search the app launcher for **Lynx**, enter a file path, or drop files into its
window. You can also run:

```sh
westfarthing --preview -- '/path/to/photo.png' '/path/to/notes.txt'
```

Sushi opens the preview; arrow keys move through the selection without wrapping.
Escape, Space, or closing Sushi returns to Lynx. Click a queued file to preview
it again. **Browse in Strata** (or **Browse in Folio** when Strata is not
installed) opens your home folder before a selection, or reveals
the current file afterward. Ctrl+B browses, F1 opens help, and Escape/Ctrl+W closes
Lynx. Lynx never edits the selected files. Sushi's own Open action uses the existing
association for that file type.

## Providers

Run `bin/setup-dependencies` for the default Office, player, Sushi, and media-codec
requirements (see [dependencies](dependencies.md)). Install a trusted Strata
release separately with `strata` on PATH.
The integration was developed against Sushi 51.2 and Strata 1.2.2. Strata's signed
upstream binary can be installed in `~/.local/bin` without installing its portal
or changing directory associations. Do not enable desktop integration when only
Westfarthing integration is wanted.

Sushi supplies the renderers and its own GTK window. Format support depends on
its installed viewers/codecs; unsupported formats can show file information or a
provider error. The [format audit](preview-audit.md) records image, document,
media, corrupt-file, and large-text results. Markdown is highlighted source in
Sushi but rendered in Strata. Office and media previews need the dependencies
above; fixture results do not guarantee support for every document or codec.
For ODP/PPTX presentations that Strata cannot preview inline, use its
**Actions → Lynx — Quick Preview** menu entry.
Lynx's theme and language follow Omarchy; Sushi and
Strata control their own appearance and localization.

## Strata selection action

The installed template is at
`share/westfarthing/strata/westfarthing-lynx/action.toml` beneath the installation
prefix. Import it using Strata **Settings → Actions**, or copy it to a new
`$XDG_CONFIG_HOME/strata/actions/westfarthing-lynx/action.toml`
(`~/.config` when XDG_CONFIG_HOME is unset). Keep the directory private (0700)
and the file owner-writable only (0600); preserve any existing custom action.

Select local files, then choose **Actions → Lynx — Quick Preview**. Strata passes
individual absolute paths as arguments, without shell expansion. The action
stays running while its Lynx controller is open; close Lynx after previewing to
finish the action. Strata's own Space preview remains its built-in preview. Otter, Pufferfish, and
Falcon and Beaver also have selection actions; see the [integration guide](strata-integration.md)
for filters, updates, and removal.

## Boundaries and troubleshooting

- Missing Sushi or a failed D-Bus request shows a retryable error in Lynx. A
  successful request means Sushi accepted it, not that a format decoded correctly.
- Only one Lynx preview session can own keyboard navigation at a time. Close or
  finish that preview before opening another. A stopped service returns to Lynx.
- Sushi is a shared desktop service. A preview from another application with a
  parent window releases Lynx navigation. Clients that also use an empty parent
  handle cannot be distinguished by Sushi's public interface; avoid concurrent
  Sushi clients. Closing Lynx deliberately never sends Sushi's global Close/Quit.
- Sushi's file-manager navigation, rename, and trash signals are not implemented
  by Lynx. Use **Browse in Strata** for location actions. There is no global Space
  hook, portal replacement, remote URL preview, or desktop-wide selection capture.
- Local paths on mounted remote filesystems can still be slow. Validation runs
  off the UI thread, but the OS must finish an outstanding filesystem request.

Integration references: [Sushi D-Bus interface](https://github.com/GNOME/sushi/blob/main/data/org.gnome.NautilusPreviewer2.xml)
and [Strata 1.2.2 custom actions](https://github.com/lgse/strata/blob/v1.2.2/docs/custom-actions.md).
