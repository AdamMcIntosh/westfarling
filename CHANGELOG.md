# Changelog

## 1.0.0 — 2026-12-08

- Add Albatross cross-computer input (`--input-share` and headless
  `input-share-check`) wrapping `lan-mouse` encrypted DTLS peer sessions with
  pinned SHA-256 certificate fingerprints, edge mapping, supervised reconnects,
  and live Wayland/PipeWire/portal diagnostics.
- Add native Omarchy Quickshell bar widget (`westfarthing.bar`) with zero idle
  overhead, live Owl countdown, right-click quick toggle, Magpie shortcut,
  categorized 29-tool `PopupCard` launcher, and `ShellIpc` launch-OSD clearing
  for `westfarthing.firefly`.
- Unify all tool windows on the shared `Wf*` Qt Quick studio component kit and
  ship 30 bespoke `QtSvg`-safe Tokyo Night flat-vector `512×512` SVG icons across
  the suite and all 29 tool launcher entries.
- Add automatic Folio file-manager fallback alongside Strata in Lynx, standalone
  per-tool guides under `docs/`, refreshed studio screenshots, and Bowerbird
  effective-diff dirty-state tracking.
- Add Jerboa mouse utilities (`--mouse`, `mouse-status`, and `mouse-jump`) with
  a scaled multi-monitor jump map, opposite-edge wrap commands, reversible
  zoom-pulse pointer location, 30-second trials and guarded `input.lua` saves
  for Hyprland auto-hide/warp policy, and a seven-subfeature Wayland audit.
- Add Magpie command palette (`--palette` and headless `commands`) searching
  Westfarthing's shared action registry, direct tool actions, Omarchy menu/app
  drawer entry points, favorites/recents, arithmetic expressions, and HEX colors.
- Expand Raven with an OCR workspace (`--ocr`), Tesseract language-pack checks,
  screenshot/file extraction into an editable buffer, explicit copying, and
  headless `ocr-check` / `ocr` commands.
- Expand Meerkat with a searchable shortcut workspace (`--shortcuts`) inspecting
  live Hyprland bindings, configured Grab & Move drag controls, compositor zoom,
  Westfarthing commands, and optional per-app JSON shortcut manifests.
- Group the tray menu into Clipboard & Text, Files, Windows, Input, Displays,
  and System & Settings submenus, and add `westfarthing tools [--json]` with
  per-tool executable and desktop-session readiness checks while keeping
  `westfarthing list [--json]` backward-compatible.
- Add Dragonfly presentation window with frozen snapshots and experimental
  portal live sharing, pen/highlighter/arrow/line/rectangle annotations,
  undo/redo/clear, zoom and pan, and isolated image providers.
- Add Hummingbird crop selection and a separate frozen/live preview window,
  explicit sharing controls, late-frame cancellation, and Qt Multimedia support.
- Add Mantis frozen-image measurements with interactive portal capture, bounded
  image loading, zoom, and explicit copying of pixel dimensions.
- Add Lark accent search, explicit UTF-8 clipboard copying, favorites, recent
  characters and installed Compose-table hints, with keyboard navigation.
- Add Wren XKB keyboard profiles with Caps Lock presets, compiler validation,
  temporary tests, timed revert, persistent saves and guarded recovery.
- Add Porcupine window pinning with explicit cross-workspace behavior, review,
  verified pin/unpin and guarded previous-state restore.
- Add Swift same-application window switching with a keyboard-driven picker,
  direct cycling commands, workspace/monitor scopes and verified focus.
- Add Hermit Crab window layouts with saved zones, drag/resize editing, monitor-aware
  placement review and guarded previous-window restoration.
- Add Squirrel workspace profiles with installed-app groups, reviewed existing-window
  reuse, separate placement review, and Omarchy monitor/workspace matching.

- Add Cuttlefish monitor profiles with discovered DDC controls, linked brightness,
  saved drafts, reviewed applies, previous-value recovery and hotplug invalidation.

- Add Woodpecker — Registry Preview with bounded .reg parsing, key trees, typed
  value/deletion previews, diagnostics, and exact snapshot/JSON exports.

- Add Moth — Theme Scheduler with daily theme pairs, a one-hour pause, reviewed
  per-user calendar timer setup, missed-event handling and setup rollback.

- Add Badger — Hosts Editor with syntax validation, save review, a fixed-target
  authenticated helper, metadata-preserving backups, conflict checks and restore.

- Add Gecko — Environment Profiles: named set/unset profiles, app and terminal
  launch review, protected saves, import/export, and headless format validation.
  Profile environments apply only to newly launched processes.

- Fix Firefly dock clicks leaving a “Launching” indicator over the app drawer
  by handling the drawer action through a small Omarchy service plugin.

- Pin Firefly to the Omarchy dock on local installation or first GUI launch,
  preserving existing dock settings and respecting later manual removal.

- Add Bowerbird — Desktop Settings: palette editing and user theme copies,
  desktop controls, default applications with optional package installation,
  launcher visibility/custom shortcuts, and named configuration profiles.
- Add change review, persistent restore points, import/export validation,
  and headless `settings-check` for Bowerbird profiles.

- Add Fox — Command Helper: headless installed-command suggestions, read-only Arch
  package-file lookup, and an opt-in interactive Bash hook that preserves existing
  handlers and exit status 127. See [setup](docs/command-helper.md).

- Add Beaver's Strata folder action and optional destination argument; preview
  and confirmation remain required before creation.
- Extend preview fixtures to spreadsheets, presentations, multipage PDF, and
  longer video; document Lynx as the presentation-preview route from Strata.

- Correct the GitHub repository name to `AdamMcIntosh/westfarthing` and update
  clone, release, contribution, and package source links.

- Make LibreOffice, mpv, Sushi, and preview codecs part of default runtime setup.
  The source helper installs only missing packages and preserves Fresh/Still choices.
- Add a reproducible preview-fixture generator and a dated format audit covering
  Strata thumbnails/previews and Lynx/Sushi.

- Add Strata selection actions for Otter, Pufferfish, and Falcon, with selection
  limits and image-extension filters. Preview/confirmation remain in each tool.

- Add Lynx — Quick Preview with Sushi, selection navigation, Strata browsing,
  and an optional Strata selection action. Desktop defaults remain unchanged.
  See [the guide](docs/quick-preview.md) for provider requirements and limits.

- Expand Chameleon with screen picking, recent color history, HEX/RGB/HSL copying,
  and named palettes. The existing launcher entry now opens the color workspace;
  copying is explicit rather than automatic after picking.

- Add Raccoon — Clipboard Tools: local text, JSON, HTML, and Markdown conversions,
  source/result preview, on-demand clipboard access, explicit copying, and a
  headless stdin command. See [the guide](docs/clipboard-tools.md) for limits.

## 0.2.0 — 2026-12-06

- Add **Otter — Bulk Rename**: literal/regex preview, collision checks, staged
  changes, cancellation, and persistent recovery/undo for one batch.
- Add **Pufferfish — Image Resizer**: fit/crop previews, PNG/JPEG export to new
  files, orientation handling, progress, and cancellation.
- Add **Beaver — File Templates**: starter and custom JSON templates, name/date
  placeholders, preview/confirmation, and atomic no-overwrite creation.
- Add **Falcon — File Inspector**: read-only process/owner/reference snapshots
  for files and folders, refresh/cancellation, and headless JSON output.
- Adopt animal names for all nine tools; keep Westfarthing as the suite name.
- Expose individual tools in app search; keep the suite and Firefly app-drawer
  entry hidden. Firefly remains available through the tray.
- Ship an opt-in login startup template and an explicit `--tray` mode that waits
  for the tray host without opening a fallback window.
- Include English, Danish, and Arabic UI and updated documentation/screenshots.
- Isolate portal tests and use software rendering for offscreen captures.

### Upgrade notes

Existing commands, desktop identities, autostart, D-Bus names, and rename state
paths remain compatible. After installation, restart Westfarthing to see the
updated tray; quitting ends any active Owl keep-awake session. Login startup is
opt-in; see the README for setup.

These are initial feature slices rather than full PowerToys parity. See the
README, template/inspector guides, and roadmap for format limits and unsupported
operations. File inspection is read-only and may be incomplete due to permissions.

## 0.1.0 — 2026-12-06

Initial tray toolbox with timed keep-awake sessions and integrations for color
picking, OCR, keyboard shortcuts, and the Omarchy application drawer.
