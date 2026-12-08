# PowerToys coverage for Westfarthing

Research date: 2026-12-06.

Direction: integrate existing Omarchy features and build the missing tools. Keep
Westfarthing accessible from one toolbar tray entry; open a window only when a
tool needs an editor, preview, or settings. Launching the suite must not open a
dashboard automatically.

## Naming

Westfarthing tools use approved animal names, following the [naming policy](naming.md).
Current mappings: Awake → **Owl**, Color Picker → **Chameleon**,
Text Extractor → **Raven**, Shortcut Guide → **Meerkat**,
App Launcher → **Firefly**, Bulk Rename → **Otter**, Image Resizer → **Pufferfish**,
File Templates → **Beaver**, File Inspector → **Falcon**, Advanced Paste → **Raccoon**, and Peek → **Lynx**.
Names in the comparison matrix below identify
Microsoft's reference utilities, not names for future Westfarthing products.
Every future tool receives its own checked name before it is exposed in the UI.

## Baseline and status

Microsoft's [utility index](https://learn.microsoft.com/en-us/windows/powertoys/)
and [repository](https://github.com/microsoft/PowerToys) currently list **31 utility
groups**. Mouse utilities contains several distinct features, so 31 is not the
number of implementation tasks. This is a dated coverage target, not a claim of
compatibility with every future PowerToys release.

**Awake and four initial integrations are implemented:** Color Picker, Text
Extractor, Shortcut Guide, and App Launcher. The integrations launch existing
providers; they do not implement all of their PowerToys counterparts' features.
Other entries remain integration candidates or proposed native implementations.

In the matrix, **integrate** means reuse a desktop/provider feature; **build**
means implement a Westfarthing feature; **hybrid** means an integration covers
only part of the desired behavior. None of those words means shipped.

## Complete coverage matrix

| # | PowerToys utility | Westfarthing approach and remaining work | Batch |
| --- | --- | --- | --- |
| 1 | Advanced Paste | Raccoon provides on-demand clipboard reads, editable input, local plain-text/JSON/HTML/Markdown conversions, preview, and explicit text copying. History, XML/CSV inference, media/AI actions, and automatic target-app paste remain outside this slice. | 2 |
| 2 | Always On Top | **Partial — Porcupine implemented:** window selection, reviewed float-and-pin/unpin, guarded previous-state restoration and verified results. Same-workspace-only topmost behavior, persistent rules and multi-window recovery remain; see [window pinning](window-pinning.md). | 1, 4 |
| 3 | Awake | Existing timed/indefinite inhibitor and tray menu. Expand settings only when needed; retain ownership-scoped release. | Shipped |
| 4 | Color Picker | Chameleon captures Hyprpicker HEX output, keeps 100 recent colors, copies HEX/RGB/rounded HSL, and edits named palettes with atomic persistence. Alpha, import/export UI, and other color spaces remain outside this slice. | 1, 2 |
| 5 | Command Not Found | Initial slice implemented as Fox: optional interactive Bash hook, installed-command suggestions, and read-only Arch package-file lookup. Installation remains separate; Zsh/Fish adapters remain unimplemented. | 3 |
| 6 | Command Palette | **Partial — Magpie implemented:** searchable Westfarthing action registry, direct tool/cycle/OCR/picker/theme commands, Omarchy menu/app-drawer/keybinding entry points, favorites/recents, local `=` arithmetic and `#HEX` color evaluation, and headless `commands --json`. Third-party extension SDK compatibility remains separate work; see [command palette](command-palette.md). | 1, 4 |
| 7 | Crop And Lock | **Partial — Hummingbird implemented:** frozen-image crops, a separate preview window, and basic user-reported desktop acceptance (2026-12-07) of experimental Qt/portal live sharing, crop preview, and Freeze. Exhaustive multi-monitor, mixed-DPI, and recovery checks, input forwarding, reparenting, and persistent crops remain; see [crop preview](crop-preview.md). | 5 |
| 8 | Environment Variables | Implemented in Gecko: named profile editing, validation, import/export, and reviewed launch with a child-only environment. Existing processes and global environment settings remain unchanged. | 3 |
| 9 | FancyZones | **Partial — Hermit Crab implemented:** named zones, visual drag/resize editing, scaled/rotated monitor placement, explicit review and previous-window restore. Automatic snap overlays, global bindings and multi-window assignments remain; see [window layouts](window-layouts.md). | 4 |
| 10 | File Explorer add-ons | Hybrid: audit Strata and thumbnail providers by file type; provide missing preview/thumbnail handlers through supported extension interfaces. Track each format separately. | 2, 5 |
| 11 | File Locksmith | Falcon inspects open handles, working directories, executables, and memory mappings through procfs. It reports process owners, incomplete information, scan time, limits, and cancellation. Read-only; advisory lock analysis and termination are outside this slice. | 2 |
| 12 | Grab And Move | Implemented in Meerkat: inspects and displays the user's actual configured Hyprland mouse-drag move/resize bindings (`movewindow`/`resizewindow`) read-only rather than replacing them; see [shortcut guide](shortcut-guide.md). | 1 |
| 13 | Hosts File Editor | Implemented in Badger: validated `/etc/hosts` editing, reviewable diff, backups, conflict checks, authenticated fixed-target helper, and guarded restore. | 3 |
| 14 | Image Resizer | Pufferfish implements batch fit/center-crop resizing, PNG/JPEG output, EXIF orientation, thumbnails, progress, cancellation, and atomic new-file publication. Inputs: static PNG/JPEG/BMP. A Strata selection action is available; other codecs, animation, and metadata guarantees remain outside this slice. | 2 |
| 15 | Keyboard Manager | **Partial — Wren implemented:** desktop XKB profiles, Caps Lock presets, compiler validation, review, 30-second runtime trials, conflict checks, persistent Keep and guarded restore. Arbitrary key/shortcut mappings, per-device and app-specific remapping remain; see [keyboard manager](keyboard-manager.md). | 4 |
| 16 | Light Switch | Implemented in Moth: selected theme pairs, daily local-time switches, one-hour pause, user systemd calendar timer, missed-event handling, and setup rollback. Sunrise/sunset scheduling remains outside this slice. | 3 |
| 17 | Mouse utilities | **Partial — Jerboa implemented:** Mouse Jump multi-monitor map and `mouse-jump` CLI, Auto Hide Cursor (`inactive_timeout` / `hide_on_key_press`) and warp policy with 30-second trials, scoped `input.lua` Keep and guarded restore, opposite-edge wrap commands, and on-demand zoom-pulse pointer locator. Passive edge-wrap plugin, Crosshairs, Mouse Highlighter, and Mouse Button Lock remain Wayland-restricted; see [mouse utilities](mouse-utilities.md). | 4, 5 |
| 18 | Mouse Without Borders | **Partial — Albatross implemented:** `lan-mouse` DTLS UDP setup and supervised session UI (`--input-share`), Wayland/Hyprland/portal readiness diagnostics, up to four directional edge peers, SHA-256 certificate fingerprint pinning (with session-only pairing discovery), emergency release chord presets, clean disconnect/reconnect teardown, and headless `input-share-check --json`. Cross-machine clipboard/file transfer and live two-host LAN verification with installed `lan-mouse` packages remain; see [cross-computer input](cross-computer-input.md). | 5 |
| 19 | New+ | Beaver implements built-in and custom JSON templates, file/folder creation, name/date placeholders, content preview, confirmation, cancellation, and atomic no-overwrite publication. A Strata folder action preselects the destination. Binary templates, arbitrary variables, and editing UI remain outside this slice. | 2 |
| 20 | Peek | Lynx integrates Sushi previews, bounded local-file selections, arrow navigation, provider recovery, and Strata browsing/custom actions. No global selection hook or changes to file associations; format support remains provider-dependent. | 2 |
| 21 | Power Display | **Partial — Cuttlefish implemented:** reads supported DDC brightness/contrast/volume, linked brightness drafts, saved profiles, reviewed writes with previous-value recovery, and hotplug invalidation. Input/power/color-temperature/rotation and laptop backlight remain. [Directions](monitor-profiles.md). | 3 |
| 22 | PowerRename | Otter implements literal/regex matching, preview, collision detection, staged swaps/chains, cancellation, and one recoverable undo batch. Local regular files only; directories, symlinks, hard links, and redo remain outside this first slice; a Strata selection action is available. | 2 |
| 23 | PowerToys Run | **Partial — Firefly + Magpie implemented:** Firefly opens Omarchy's desktop app drawer without creating a competing app index, while Magpie shares the suite command registry and adds local arithmetic and HEX color evaluation. Broader file/web/unit providers remain separate; see [command palette](command-palette.md). | 1, 4 |
| 24 | Quick Accent | **Partial — Lark implemented:** searchable Latin accents/ligatures, explicit clipboard copying, favorites, recent characters and installed Compose-table hints. Direct insertion, hold-key activation, non-Latin sets and stacked marks remain; see [accent picker](accent-picker.md). | 4 |
| 25 | Registry Preview | Implemented in Woodpecker: bounded `.reg` parsing, key tree, ordered value/deletion previews, validation, exact snapshot and JSON export. No Wine or Windows registry import. | 3 |
| 26 | Screen Ruler | **Partial — Mantis implemented:** portal screenshots, bounded image loading, manual pixel measurements, zoom and explicit numeric copying. Live desktop overlays, automatic edge detection and mixed-DPI capture acceptance remain; see [screen ruler](screen-ruler.md). | 5 |
| 27 | Shortcut Guide | Implemented in Meerkat: live Hyprland binding inspection (including drag move/resize and compositor zoom), Westfarthing command listing, optional per-app JSON manifests (`~/.config/westfarthing/shortcuts/*.json`), headless `shortcuts --json`, and one-click launch of Omarchy's interactive bindings menu; see [shortcut guide](shortcut-guide.md). | 1, 4 |
| 28 | Text Extractor | Implemented in Raven: Tesseract language-pack readiness checks (`OMARCHY_OCR_LANGS`), portal screenshot and bounded local-image OCR into an editable buffer with explicit clipboard copy, headless `ocr-check`/`ocr`, plus Omarchy frozen-region capture launch; see [text extractor](text-extractor.md). | 1, 2 |
| 29 | Window Hopper | **Partial — Swift implemented:** exact-class window selection, stable forward/backward cycling, workspace/monitor filters, event refresh, guarded focus and verification. Group traversal, identity aliases, shortcut setup and live XWayland checks remain; see [window switching](window-switcher.md). | 4 |
| 30 | Workspaces | **Partial — Squirrel implemented:** saved desktop app groups, existing-window reuse, separate launch/placement review, monitor identity checks and slow-window handling. Custom arguments use Bowerbird launchers. Geometry/session capture and placement restoration remain; see [workspace guide](workspace-profiles.md). | 4 |
| 31 | ZoomIt | **Partial — Dragonfly implemented:** dedicated presentation window with frozen images and experimental Qt/portal live sharing, pen/highlighter/arrow/line/rectangle annotations in source-pixel coordinates, undo/redo/clear, and zoom/pan. Direct desktop-wide drawing overlays, compositor zoom integration, break timers, and screen recording remain; see [presentation tools](presentation-tools.md). | 1, 5 |

### Mouse utilities checklist

The [Microsoft utility index](https://learn.microsoft.com/en-us/windows/powertoys/)
lists these seven features under Mouse utilities. Each needs its own capability
check and test; do not mark the group complete after implementing one overlay.

- [x] Auto Hide Cursor: idle/typing policy (`cursor:inactive_timeout`, `cursor:hide_on_key_press`) with 30-second trials, scoped `input.lua` Keep, and guarded restoration (Jerboa).
- [ ] CursorWrap: Hyprland focus/workspace warp policy and explicit `--edge` monitor-edge traversal implemented in Jerboa; passive continuous motion edge-wrapping requires a compositor plugin.
- [ ] Find My Mouse: on-demand monitor/coordinate locator and reversible compositor zoom pulse implemented in Jerboa; background shake-to-find activation remains unimplemented on Wayland.
- [ ] Mouse Button Lock: audited as Wayland-restricted without a virtual-pointer daemon; not emulated in Jerboa.
- [ ] Mouse Highlighter: audited as Wayland-restricted without privileged `/dev/input` + `wlr-layer-shell` click-through daemon.
- [x] Mouse Jump: scaled/rotated multi-monitor overview map and verified `hyprctl dispatch movecursor` relocation + headless `mouse-jump` (Jerboa).
- [ ] Mouse Pointer Crosshairs: audited as Wayland-restricted in Hyprland 0.57 without a compositor plugin.

Consult the [mouse utilities documentation](https://learn.microsoft.com/en-us/windows/powertoys/mouse-utilities)
and individual feature pages while writing their specifications.

### Feature depth that must not be lost

- [Advanced Paste](https://learn.microsoft.com/en-us/windows/powertoys/advanced-paste)
  contains more than clipboard history. Inventory supported conversions and
  optional AI actions individually before declaring parity.
- [Crop And Lock](https://learn.microsoft.com/en-us/windows/powertoys/crop-and-lock)
  distinguishes live thumbnails, interactive reparenting, and frozen screenshots.
  Westfarthing must report which modes it actually supports.
- [File Explorer add-ons](https://learn.microsoft.com/en-us/windows/powertoys/file-explorer)
  includes different preview and thumbnail format lists. Track SVG, PDF, Markdown,
  source code, G-code, binary G-code, QOI, and STL where applicable. A general
  file-open action does not cover those handlers.
- [Power Display](https://learn.microsoft.com/en-us/windows/powertoys/power-display)
  extends beyond brightness to contrast, monitor audio, input selection, rotation,
  color temperature, power, linked brightness, and profiles. Hardware support
  determines which controls can be exposed.
- [Registry Preview](https://learn.microsoft.com/en-us/windows/powertoys/registry-preview)
  concerns Windows registry files. A Linux config editor would be a separate
  utility, not equivalent coverage.
- [Workspaces](https://learn.microsoft.com/en-us/windows/powertoys/workspaces)
  concerns restoring application arrangements, not just selecting a workspace.

## Locally verified integration starting points

Read-only inspection of the installed Omarchy distribution found:

| Capability | Existing entry point/evidence | Important distinction |
| --- | --- | --- |
| Color selection | `hyprpicker -a`; used by `default/hypr/bindings/utilities.lua` | Copies a selected color; history and a format editor are separate. |
| OCR | `omarchy capture text`; its script uses region capture, Tesseract, and `wl-copy` | Check installed OCR language data and cancellation/error behavior. |
| Shortcut lookup | `omarchy menu keybindings`; `omarchy-menu-keybindings` reads configured bindings | Includes desktop shortcuts, not a complete per-application guide. |
| Launcher | Omarchy menu and app drawer bindings in `default/hypr/bindings/utilities.lua` | Discover the supported shell invocation before adding an adapter. |
| Move/resize | Super+left/right drag in `default/hypr/bindings/tiling.lua` | Defaults may be overridden by the user's configuration. |
| Float and pin | `omarchy hyprland window pop` | Also changes floating state, size/position, and workspace visibility; not an exact Always On Top replacement. |
| Zoom | Zoom/reset functions in `default/hypr/bindings/utilities.lua` | No evidence here of a full live drawing/recording experience. |
| Display brightness | `omarchy brightness display ddc <monitor> ...` | Does not prove all DDC controls or hardware capabilities. |
| Clipboard history | `omarchy menu clipboard` | Does not provide Advanced Paste conversions. |
| Theme selection | `omarchy theme switcher` and `omarchy theme set` | Scheduling remains a Westfarthing feature. |

`hyprpicker`, `tesseract`, `wl-copy`, `ddcutil`, `folio`, and `omaview` resolve on
this machine. Provider presence is not a functional test. Packaged files under
`/usr/share/omarchy/` are references, not files for Westfarthing to modify.

## Implementation sequence

### Batch 1: a suite that stays in the toolbar

- [x] Provide stable IDs, labels, executable checks, and headless `list --json`
  for the four original provider integrations.
- [x] Extend the registry (`westfarthing tools --json`) to all native tools,
  settings, supported actions, and desktop-session capability checks
  (Wayland, Hyprland, D-Bus, desktop portal, PipeWire, user systemd, and
  installed Tesseract language data). Executable presence alone is not readiness.
- [x] Keep one tray icon and independent tool windows.
- [x] Group the tray into Clipboard & Text, Files, Windows, Input, Displays,
  and System & Settings (including Bowerbird's on-demand settings window).
- [x] Add provider execution through asynchronous processes/D-Bus with structured
  arguments, duplicate-launch protection, and visible failure reporting.
- [x] Implement launch actions for color picking, OCR, shortcut lookup, and the
  existing launcher. Chameleon, Raven, and Meerkat now also have native workspaces.
- [x] Expose and document the configured move/resize and zoom controls (in Meerkat).
- [x] Explain unavailable providers for exposed integrations. Lynx reports its
  provider errors in its window; the original integrations report them in the tray.
- [x] Keep Awake's session lifetime independent of every other tool's windows.

Exit criteria: each exposed action runs against a supported provider, cancellation
is handled, unavailable providers are explained, and opening/closing other tools
does not stop Awake. A tray shortcut is not full parity for a utility with more
features.

### Batch 2: file and clipboard tools

Build PowerRename, Image Resizer, New+, File Locksmith, Advanced Paste basics,
and color history. Audit preview providers for Peek and file-manager add-ons.

Start with PowerRename and Image Resizer: both can provide useful native features
with isolated temporary-file tests. Require a preview before bulk changes,
collision checks, explicit output locations, cancellation, and recovery for
partially completed operations. Verify the file manager's extension API before
promising context-menu integration.

### Batch 3: settings and system tools

Build environment profiles, hosts editing, theme schedules, `.reg` preview,
package suggestions, and monitor profiles. Privileged writes belong in small,
reviewable helpers; the tray process stays unprivileged. Show the difference
between saved settings and changes that require a new process/session.

### Batch 4: window and input workflows

Build saved layouts, workspace launch profiles, window cycling, remapping UI,
accent insertion, and additional palette/search actions. Prototype target-window
tracking first: opening a menu can change focus, so an action must retain the
intended target and detect when it disappears. Test mixed DPI, multiple monitors,
native Wayland, and XWayland separately.

### Batch 5: capture, overlays, and cross-computer input

Build ruler and presentation overlays, crop modes, the remaining mouse features,
preview formats, and input-sharing integration. Resolve compositor/portal and
input permissions with executable prototypes before marking a feature feasible.
If a Windows behavior cannot be reproduced, record the exact unsupported mode
and provide the useful supported modes without claiming full parity.

## Engineering and acceptance rules

- Reuse the existing C++/Qt project, theme and translation support. Keep provider
  adapters separate from UI and from file-operation backends.
- Pass command arguments as arrays; never interpolate file paths or clipboard
  contents into shell commands. Do slow work asynchronously.
- Capture and input features use supported desktop/portal mechanisms. Avoid
  global config rewrites as a substitute for an integration.
- Persist Westfarthing settings separately. Desktop configuration changes, where
  necessary, must be explicit, scoped, reversible, and preserve user overrides.
- Use isolated fake providers and temporary files for tests. Do not test bulk
  rename, hosts writes, key remapping, or process termination on user data.
- Verify failure, cancellation, permissions, provider restart, external edits,
  and partial completion in addition to the successful path.
- Validate visible windows/menus in light/dark themes and translated/RTL layouts.
- Track status as planned, prototype, partial, or complete per feature. Completion
  requires working behavior and tests, not a menu item or a dependency check.

## Next deliverable

The first Batch 1 slice is implemented: four provider actions, executable
availability checks, asynchronous launches, persistent errors, duplicate-launch
protection, and headless integration listing. Settings, richer session capability
checks, broader category grouping, and bindings for move/resize/zoom remain.
Otter now implements the first bulk-rename slice of Batch 2, including a tray
entry, portal selection, preview/confirmation window, headless JSON preview,
no-overwrite moves, and persistent undo/recovery. Tests cover collisions, external
edits, swaps, interrupted staging, journal failures, and real-window interaction.
Pufferfish now implements the first Image Resizer slice: image/folder portal
selection, fit and crop previews, PNG/JPEG export to new files, orientation,
progress, and cancellation. It has headless JSON preview and isolated tests for
geometry, orientation, collisions, source changes, partial export, and UI
confirmation. Beaver now implements the first file-template slice (New+):
built-in and custom JSON templates, name/date substitution, preview, confirmation,
and atomic no-overwrite creation. Falcon implements the first read-only
file-to-process inspection slice, including visible procfs references, incomplete
results, refresh, and headless JSON snapshots. Raccoon implements the initial clipboard transformation slice with bounded asynchronous conversion, explicit reads/copies, draft protection, and a headless stdin command. Chameleon now includes color history, alternate representations, and named palettes. Lynx now integrates Sushi previews and Strata browsing/selection actions. Strata selection actions now launch Otter, Pufferfish, Falcon, Lynx, and Beaver. The [Strata integration checklist](strata-integration.md) records live selection/menu checks and backend validation. The [format audit](preview-audit.md) now records 25 fixtures, Office/media dependencies, multipage PDF navigation, and visible video playback. Presentations use Lynx where Strata lacks inline previews. Beaver’s folder-destination handoff is implemented. Fox now implements the first Batch 3 slice: optional interactive Bash command-not-found handling, bounded headless lookup, installed-command spelling suggestions, and Arch package-file suggestions. See [Fox setup and limitations](command-helper.md). Bowerbird adds the requested desktop configuration manager ahead of Gecko: theme editing, supported desktop/default-app settings, launcher management, and saved configuration profiles with review and restore. See [Bowerbird](desktop-settings.md). Gecko now implements environment-variable profiles with literal set/unset operations, protected saves, import/export, launch review, and explicit child-only environments. See [Gecko](environment-profiles.md). Badger now adds validated hosts editing with authenticated saves, metadata-preserving backups, and guarded restore. See [Badger](hosts-editor.md). Moth now adds daily theme scheduling, a one-hour override, and user calendar timers. See [Moth](theme-scheduler.md). Woodpecker now adds read-only registry parsing, tree/value previews, diagnostics and snapshot exports. See [Woodpecker](registry-preview.md). Cuttlefish now adds supported DDC controls, saved drafts, reviewed applies and recovery. See [Cuttlefish](monitor-profiles.md). Squirrel now adds app-group profiles with reviewed reuse and window placement. See [Squirrel](workspace-profiles.md). Hermit Crab now adds saved zones, visual editing, reviewed placement and restoration. See [Hermit Crab](window-layouts.md). Swift now adds same-application selection and cycling with guarded focus. See [Swift](window-switcher.md). Porcupine now adds reviewed window pinning and restore. See [Porcupine](window-pinning.md). Wren now adds XKB keyboard profiles with temporary tests, Keep and recovery. See [Wren](keyboard-manager.md). Lark now adds explicit accent copying, favorites, recent characters and Compose hints. See [Lark](accent-picker.md). Mantis now adds frozen-image pixel measurements and portal capture. See [Mantis](screen-ruler.md). Hummingbird now adds frozen crop previews and an experimental live-sharing path, with basic user-reported desktop acceptance of live sharing, crop preview, and Freeze recorded on 2026-12-07 (multi-monitor, mixed-DPI, and recovery testing remain open). See [Hummingbird](crop-preview.md). Dragonfly now adds a dedicated presentation window reusing that capture pipeline with source-pixel annotations (pen, highlighter, arrow, line, rectangle), undo/redo/clear, and zoom/pan; direct desktop-wide drawing overlays, compositor zoom coordination, timers, and recording remain open. See [Dragonfly](presentation-tools.md). Batch 1 tray grouping and the full 30-tool session-readiness registry (`westfarthing tools --json`) are now implemented. Raven (`--ocr`) and Meerkat (`--shortcuts`, including Grab & Move and compositor zoom inspection) now provide native workspaces. Magpie (`--palette`) now exposes the shared action registry with favorites/recents and local arithmetic/HEX evaluation. See [Magpie](command-palette.md). Jerboa (`--mouse`) now implements Mouse Jump, Auto Hide Cursor, warp policy trials/saves, opposite-edge wrap commands, zoom-pulse pointer location, and the seven-feature Wayland capability audit. See [Jerboa](mouse-utilities.md). Albatross (`--input-share`) now adds `lan-mouse` cross-computer input setup, SHA-256 DTLS fingerprint pinning, supervised session start/disconnect/reconnect, and `input-share-check --json`, bringing initial coverage across **all 31 PowerToys utility groups**; all 28 GUI tools also share the unified Westfarthing studio UI kit. See [Albatross](cross-computer-input.md). Remaining follow-ups are feature-depth expansions within existing groups: live two-machine `lan-mouse` acceptance, additional File Explorer preview/thumbnail format handlers, and the partial-slice items tracked in the matrix above.
All 31 groups remain in scope; this sequence keeps the first additions useful
while the compositor-dependent features receive the investigation they need.
