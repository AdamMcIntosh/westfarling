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
- Installation ships a Strata action template under
  `share/westfarthing/strata/westfarthing-lynx/action.toml`. Importing or copying
  it is a separate user setup step; installing Westfarthing does not modify
  Strata's configuration automatically.
- The development machine has Sushi 51.2, Strata 1.2.2, and the Lynx action
  installed. This local setup is not an Omarchy package publication.

See the [Lynx guide](quick-preview.md) for setup, controls, and shared-service limits.
The template follows Strata's documented command-action format; a complete
interactive check of its menu and action lifecycle remains on the checklist below.

## Next deliverable: selection actions

| Tool | Planned Strata entry point | Required behavior |
| --- | --- | --- |
| Otter | Selected local files → Bulk Rename | Open the rename preview; no rename without confirmation. Enforce Otter's supported input rules. |
| Pufferfish | Selected supported images → Image Resizer | Open resize settings and preview; retain explicit output location and confirmation. |
| Falcon | One selected local file or folder → File Inspector | Open a read-only inspection. Do not silently discard extra selections. |

These three actions are planned, not installed or shipped yet. Beaver's
folder-destination action is a later candidate requiring an explicit destination
handoff; do not imply support from the existing templates window alone.

Acceptance checklist:

- [ ] Verify Lynx's installed action appears for supported selections, opens the
  intended files, and finishes cleanly when its controller closes.
- [ ] Add and verify Otter, Pufferfish, and Falcon action templates with accurate
  file/folder filters and selection limits.
- [ ] Pass paths as separate arguments; test spaces, Unicode, leading hyphens,
  and shell metacharacters without evaluating them.
- [ ] Check empty, mixed, unsupported, and oversized selections, missing providers,
  cancellation, and duplicate launches.
- [ ] Preserve existing custom actions during setup. Document installation,
  updates, removal, and any necessary Strata reload.
- [ ] Test the interactive Strata menu and lifecycle with temporary fixture files,
  in addition to isolated backend tests.

## Preview and thumbnail coverage

Preview rendering and file-manager thumbnails are separate capabilities. Keep an
explicit record of each provider/version and format before marking coverage done.

| Format | Sushi preview evidence | Strata preview / thumbnail evidence |
| --- | --- | --- |
| PNG | Temporary fixture displayed | Audit pending |
| Plain text | Temporary fixture displayed | Audit pending |
| PDF | One-page temporary fixture displayed | Audit pending |
| Markdown | Highlighted source displayed; not rendered Markdown | Audit pending |
| Other images, SVG, Office, audio, video | Not yet verified | Audit pending |

The next audit should test representative fixtures, unsupported/corrupt files,
and large inputs. Build add-ons only for confirmed gaps using supported extension
interfaces. Do not replace Strata's own Space preview or use private decoder APIs.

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
