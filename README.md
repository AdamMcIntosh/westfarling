![Westfarthing toolbox](docs/toolbox.png)

# Westfarthing

A toolbar toolbox for Omarchy, built in C++ and Qt. One tray icon provides a
keep-awake timer and quick access to useful desktop tools. No dashboard opens
at startup. English, Danish, and Arabic are included, with live Omarchy theme
and language support.

## Tools

| Name | What it does | Provider |
| --- | --- | --- |
| **Albatross** | Shares keyboard and mouse across LAN computers over encrypted DTLS with pinned SHA-256 fingerprints | `lan-mouse`; [cross-computer input guide](docs/cross-computer-input.md) |
| **Jerboa** | Relocates and locates the pointer across monitors and manages Hyprland cursor policy | Hyprland; [mouse utilities guide](docs/mouse-utilities.md) |
| **Magpie** | Searches and runs Westfarthing tools, desktop actions, quick math, and HEX color lookups | Shared action registry + Omarchy menu; [command palette guide](docs/command-palette.md) |
| **Dragonfly** | Annotates and zooms frozen images or experimental live screen shares in a presentation window | Qt Multimedia + ScreenCast portal; [presentation guide](docs/presentation-tools.md) |
| **Hummingbird** | Cropped frozen images and experimental live screen previews | Qt Multimedia + ScreenCast portal; [crop preview guide](docs/crop-preview.md) |
| **Mantis** | Measures screenshot/image pixel dimensions with zoom | Screenshot portal; [screen ruler guide](docs/screen-ruler.md) |
| **Lark** | Finds accents, copies characters and shows Compose hints | Wayland clipboard; [accent picker guide](docs/accent-picker.md) |
| **Wren** | Saves and tests desktop keyboard profiles with timed revert | Hyprland + XKB; [keyboard guide](docs/keyboard-manager.md) |
| **Porcupine** | Reviews window pinning, unpinning and previous-state restore | Hyprland; [pinning guide](docs/window-pinning.md) |
| **Swift** | Switches between windows of the same application | Hyprland; [window switching guide](docs/window-switcher.md) |
| **Hermit Crab** | Designs saved window zones with reviewed placement and restore | Hyprland; [window layout guide](docs/window-layouts.md) |
| **Squirrel** | Saves app groups, reuses windows and reviews workspace placement | Omarchy + Hyprland; [workspace guide](docs/workspace-profiles.md) |
| **Cuttlefish** | Supported DDC brightness, contrast, volume and saved monitor profiles | Native, reviewed changes; [monitor guide](docs/monitor-profiles.md) |
| **Woodpecker** | Inspects Windows .reg files with a tree, validation, and snapshot export | Native, read-only; [registry guide](docs/registry-preview.md) |
| **Moth** | Schedules light/dark theme switches with a temporary pause | Omarchy + user systemd timer; [schedule guide](docs/theme-scheduler.md) |
| **Badger** | Reviews and edits hosts mappings with authenticated saves, backups, and restore | Native; [hosts guide](docs/hosts-editor.md) |
| **Gecko** | Launches apps or terminals with saved environment-variable profiles | Native; [profile guide](docs/environment-profiles.md) |
| **Bowerbird** | Desktop themes, settings, default apps, launcher visibility, and saved profiles | Omarchy + native editor; [settings guide](docs/desktop-settings.md) |
| **Fox** | Suggests installed commands and packages for missing terminal commands | Optional Bash hook + pacman; [setup and usage](docs/command-helper.md) |
| **Owl** | Keeps the desktop awake for 30 minutes, 1 hour, 2 hours, or indefinitely | Westfarthing idle inhibitor + `westfarthing.bar`; [keep-awake guide](docs/keep-awake.md) |
| **Lynx** | Quick file previews, selection navigation, and Strata or Folio browsing | Sushi + Strata / Folio; [preview guide](docs/quick-preview.md) |
| **Chameleon** | Picks colors, copies HEX/RGB/HSL, and saves history and named palettes | Native workspace + hyprpicker; [color guide](docs/color-picker.md) |
| **Raven** | Extracts text via OCR with language checks, editable preview, and region capture | Native workspace + Omarchy capture + Tesseract; [OCR guide](docs/text-extractor.md) |
| **Meerkat** | Inspects live Hyprland bindings, Grab & Move drag controls, zoom, and app manifests | Native workspace + Omarchy bindings menu; [shortcut guide](docs/shortcut-guide.md) |
| **Firefly** | Opens the application drawer | Omarchy shell (`westfarthing.firefly`) |
| **Otter** | Previews and applies bulk file renames with recoverable undo | Westfarthing; [bulk rename guide](docs/bulk-rename.md) |
| **Falcon** | Shows processes using a file or folder | Westfarthing; [inspector guide](docs/file-inspector.md) |
| **Beaver** | Creates files and folders from reusable templates | Native; [template format](docs/file-templates.md) |
| **Raccoon** | Previews local clipboard text conversions and copies results | Native; [clipboard guide](docs/clipboard-tools.md) |
| **Pufferfish** | Resizes image copies with fit/crop previews and batch export | Westfarthing; [image resizer guide](docs/image-resizer.md) |

Tools use animal names; Westfarthing remains the suite name. Functional descriptions appear alongside
names in the menu and are translated; names keep their original spelling.
See the [naming policy and references](docs/naming.md). Each tool's guide under
`docs/` documents its exact supported scope, shortcuts, headless commands, and
Wayland/provider constraints.

## Requirements

Build dependencies: a C++17 compiler, CMake, Make, Qt 6 base (including Widgets,
D-Bus, and Test), declarative/Quick Controls 2, SVG and Wayland support, D-Bus
utilities, and a font such as DejaVu. The supported desktop is Omarchy on
Hyprland/Wayland; automated tests also run offscreen.

The Arch packages used by CI are:

```sh
sudo pacman -S --needed base-devel cmake dbus python python-gobject qt6-base qt6-declarative qt6-multimedia qt6-svg qt6-wayland ttf-dejavu
```

Default runtime setup includes **LibreOffice**, **mpv**, **Sushi**, and the
GStreamer codecs needed for media previews. Existing packages are reused; either
LibreOffice Fresh or Still is accepted. See the
[dependency setup guide](docs/dependencies.md) and the
[preview format audit](docs/preview-audit.md). This does not change file associations.

Desktop integrations additionally need the existing Omarchy commands and their
providers. `westfarthing tools --json` inspects all 30 tools along with live
Wayland, Hyprland, D-Bus, desktop-portal, PipeWire, user-systemd, and OCR
language-data readiness (`westfarthing list --json` remains stable for the four
original provider integrations). Albatross uses `lan-mouse` (`pacman -S lan-mouse`)
for live cross-computer input sharing; Lynx additionally needs Sushi and Strata (see the
[Strata integration guide](docs/strata-integration.md)). OCR language
data must be installed separately: Raven follows `OMARCHY_OCR_LANGS`, defaulting
to `eng`. Executable availability alone does not prove the desktop session is ready.

## Build and install

For the current development utilities, clone `dev`, then build and install:

```sh
git clone --branch dev https://github.com/AdamMcIntosh/westfarthing.git
cd westfarthing
bin/setup-dependencies
bin/build
bin/test
cmake --install build --prefix ~/.local
```

Search the app launcher for **Westfarthing**, a tool name, or its function (for
example, **Pufferfish** or **Image Resizer**). Each listed tool opens directly.
The app drawer is available from the Firefly dock shortcut and the tray,
so it cannot reopen itself from its own results. The suite
itself is hidden from the launcher; run `westfarthing --tray` to start its tray.
After an update, choose **Quit** in the old tray instance before relaunching it.
Quitting ends any active Owl session.

The repository, application, and executable now consistently use **Westfarthing**
(`westfarthing`).

[Westfarthing 0.2.0](https://github.com/AdamMcIntosh/westfarthing/releases/tag/v0.2.0)
is released. Lynx, Raccoon, and the expanded Chameleon workspace are available in source builds
and are not part of v0.2.0.
The Omarchy package recipe is submitted in
[omarchy-pkgs PR #4986](https://github.com/omacom/omarchy-pkgs/pull/4986), pending
maintainer review and publication. It has built and passed its offscreen tests
in Omarchy's isolated x86_64 package builder; aarch64 validation is pending.
It is not yet available through Omarchy's package repositories.

The recipe lives in `omacom/omarchy-pkgs`, rather than this repository, and tracks
future GitHub releases automatically. Until it lands, CI continues installing
its bootstrap dependencies directly. Use the source installation above meanwhile.

### Strata selection actions

Source builds on `dev` ship optional Strata menu actions for **Lynx**, **Otter**,
**Pufferfish**, **Falcon**, and **Beaver**. File tools receive the selected files;
Beaver receives one destination folder. Rename, resize, and template creation
still require preview and confirmation. You can also preselect Beaver's folder:

```sh
westfarthing --templates -- '/path/to/destination'
```

See the
[setup and removal guide](docs/strata-integration.md). Desktop defaults and
file-selection dialogs remain unchanged.

### Omarchy desktop integration

The current build installs a standalone application in `~/.local/bin`, with its
individual tool launchers and icon under `~/.local/share`. **Firefly** opens
Omarchy's full app drawer, including all installed, visible Omarchy applications
and Westfarthing tools. It does not filter the drawer to Westfarthing. Its own launcher
entry is hidden to avoid reopening the drawer and triggering an application loading indicator.

A local installation automatically pins **Firefly** to the Omarchy dock (sidebar).
System installations do this on each user's first Westfarthing GUI/tray launch.
Existing pins, dock position, and visibility are preserved. Setup runs once per
user, so removing Firefly from the dock stays respected across launches/updates.
The completion marker lives in `$XDG_STATE_HOME/westfarthing/firefly-dock-v1`
(default `~/.local/state/westfarthing/`). To add it again manually:

```sh
omarchy dock pin westfarthing-ost-in-edhil
```

The historical desktop ID remains stable; its displayed name is Firefly.

When running, Westfarthing registers a tray icon that Omarchy's existing tray
widget displays automatically. To start it at login after a local installation:

```sh
install -Dm644 ~/.local/share/westfarthing/autostart/westfarthing.desktop \
  ~/.config/autostart/westfarthing.desktop
```

The template uses `--tray` and records the installed executable path so
`systemd-xdg-autostart-generator` starts it reliably even for `~/.local/bin`
installations, staying in the tray while the shell loads without activating an
awake timer or opening the app drawer. In Omarchy's collapsible tray widget,
hover `<` and pin **Westfarthing** if you want its icon permanently visible on
the bar outside the drawer. Remove `~/.config/autostart/westfarthing.desktop`
to disable login startup. For a system installation, the template is under
`/usr/share/westfarthing/autostart/`.

Firefly installs and enables the small `westfarthing.firefly` service plugin to
open the drawer without a lingering “Launching” indicator. Its files are managed
by Westfarthing setup under `~/.config/omarchy/plugins/westfarthing.firefly/`.

Westfarthing also ships a native Omarchy bar widget (`westfarthing.bar`) with a
live Owl keep-awake indicator/countdown, right-click quick toggle, and a
categorized `PopupCard` launcher for all 29 interactive tools, including live
theme, English/Danish/Arabic, and RTL support. Setup syncs its files under
`~/.config/omarchy/plugins/westfarthing.bar/` without altering your bar layout
uninvited; place it on the bar with:

```sh
omarchy bar put westfarthing.bar --section right
```

See the [bar widget guide](docs/bar-widget.md) for placement, controls, and how
it relates to `westfarthing --tray`.

The submitted application package installs the executable under `/usr/bin` and
the launcher and icon under `/usr/share`. Once it is published and installed,
remove the earlier local installation with `xargs -d '\n' rm -- < build/install_manifest.txt`
if that manifest still lists only your `~/.local` installation. This prevents the
local binary and launcher from shadowing the packaged version. A native bar
plugin would require its own implementation and installation instructions.

## File templates

**Beaver — File Templates** is available from app search and the tray. Choose a
template, output name, and destination; preview the paths and contents, then
confirm creation. Existing files are never replaced. Includes four starter
templates and a custom JSON catalog with name/date placeholders. See the
[template guide](docs/file-templates.md) for examples and limits.

## Using the toolbox

Open the tray menu and select a tool. Owl's **Start** actions select a duration;
**Stop Owl** releases its inhibitor. Opening or closing another tool leaves
Owl running. **Quit** releases the inhibitor and closes provider processes owned by this
instance. Detached Strata windows and the shared Sushi service remain independent.

Owl pauses automatic locking and the screensaver through
`org.freedesktop.ScreenSaver`. Manual lock and suspend still work. It leaves
power settings, Omarchy's stay-awake toggle, and other applications' inhibitors
alone. Timed sessions expire automatically. A service restart ends the session
and reports an error; quitting or a crash releases this application's inhibitor.
Login startup is optional (see above). There is no separate display-off mode.

Missing dependencies appear beside disabled actions. Provider failures produce a
notification and stay in the tray menu until dismissed. Escape cancels the screen
pickers; Chameleon's cancellation exit code is handled explicitly. Providers cannot
be launched twice while their command is running.

Without a system tray, Westfarthing opens the Owl window. You can also request
it explicitly with `westfarthing --window`. Keep that window open for its session;
closing it releases its inhibitor. Otter is also available from that window; the four provider integrations are available in tray mode.

| Window shortcut | Action |
| --- | --- |
| Space | Start or stop Owl |
| ? | Show shortcuts |
| Escape | Close shortcuts |
| Q | Quit and release Owl |

To inspect tools and session readiness without a display:

```sh
westfarthing tools
westfarthing tools --json
westfarthing list
westfarthing list --json
```

`westfarthing tools --json` lists all native tools and provider integrations,
their tray categories (`Clipboard & Text`, `Files`, `Windows`, `Input`,
`Displays`, `System & Settings`), headless subcommands, missing executables, and
session checks. `westfarthing list [--json]` preserves stable IDs, display names,
provider commands, arguments, missing executables, availability, and running
state for the four original provider integrations. Running state describes that
invocation, not an already-running tray instance. Owl is controlled through
its tray menu. Existing CLI IDs and `org.westfarthing.Awake` remain stable for
compatibility.

## Otter — Bulk Rename

Included in Westfarthing 0.2.0.

![Otter rename preview](docs/rename.png)

Open **Otter — Bulk Rename** from the tray, or run:

```sh
westfarthing --rename
westfarthing --rename /path/to/photo-01.jpg /path/to/photo-02.jpg
```

Select files through the desktop portal, or drop files onto the window. Enter
literal find/replacement text or enable regular expressions (`\1`, `\2`, etc.
refer to captured groups). Matching is case-sensitive by default. The final
extension is preserved unless **Include extension** is selected; for example,
`photo.tar.gz` preserves `.gz`. Choose **Preview**, inspect the full before/after
paths and any conflicts, then **Apply rename…** and confirm.

Files stay in their existing folders. This first version supports local regular
files, excluding directories, symlinks, and hard-linked files. It checks for
invalid names, duplicate destinations, existing files, and changes since the
preview. Swaps and rename chains use temporary names; destination files are
never overwritten. Operations run off the UI thread. Cancellation stops between
moves, so a partially completed batch may need **Undo / Recover…**.

One batch is retained for undo across restarts in
`$XDG_DATA_HOME/westfarthing/rename/journal.json` (normally
`~/.local/share/westfarthing/rename/journal.json`). Reopening Otter shows the
saved paths. **Undo / Recover…** restores original names, including after an
interruption. If a file was changed, moved, or replaced externally, recovery
stops and retains its record; keep the record and any `.westfarthing-*` staging
files for manual recovery. The journal records names and identities, not file
contents, and is not a backup. **Forget undo…** explicitly removes a completed
batch's record so another batch can begin. An unfinished record cannot be forgotten
through the UI. Concurrent operations share an exclusive journal lock.

Preview from a terminal without a display (JSON on stdout, exit 0 when valid):

```sh
westfarthing rename-preview --find photo --replace shire -- /path/to/photo-01.jpg
westfarthing rename-preview --regex --find '^(.+)-([0-9]+)$' --replace '\2-\1' -- /path/to/photo-01.jpg
```

Additional options: `--ignore-case` and `--include-extension`. The CLI only previews;
applying and undoing use the confirmation dialogs. A missing desktop file chooser
is reported in the window; drag-and-drop and command-line file selection remain
available. File-manager context-menu integration and redo are not implemented.

| Shortcut | Action |
| --- | --- |
| Ctrl+O | Select files |
| Ctrl+Enter | Preview |
| Ctrl+Z | Confirm undo/recovery |
| Ctrl+W | Close the rename window |
| F1 or Ctrl+? | Show help |

Closing this tool leaves the tray's Owl session running. If a rename is busy,
closing requests cancellation; close again after it stops.

## Pufferfish — Image Resizer

Included in Westfarthing 0.2.0.

![Pufferfish resize preview](docs/resize.png)

Open **Pufferfish — Image Resizer** from the tray or the fallback window, or run:

```sh
westfarthing --resize
westfarthing --resize /path/to/photo.jpg /path/to/drawing.png
```

Select or drop images, choose an existing output folder through the desktop
portal, and set the pixel bounds, mode, and format. **Fit inside** preserves the
whole image's aspect ratio within those bounds. **Fill / center crop** crops the
center to produce the exact dimensions. Both modes can enlarge smaller images.
Choose **Preview** to see the resized thumbnails, resulting dimensions, output
paths, and errors. Confirm **Export copies…** to write the batch.

This first version reads static PNG, JPEG, and BMP files and writes PNG or JPEG.
EXIF orientation is applied before resizing. PNG preserves transparency; JPEG
composites transparency over white and offers quality from 1 to 100. Thumbnails
preview geometry and transparency, not JPEG compression artifacts. Metadata
preservation is not guaranteed. Animated images (including APNG), vector images,
other codecs, and file-manager context menus are outside this slice. Limits are
500 inputs, 256 MiB per encoded input, 32 megapixels per image, and dimensions
from 1 to 16384 pixels; Qt may reject an image that exceeds its allocation limit.

Outputs are named `original-WIDTHxHEIGHT.png` or `.jpg`, using the actual result
size. Duplicate or existing destinations block export. Sources are fingerprinted
and checked again at export. Each output is encoded in a temporary directory,
then published with an atomic no-replace rename. Originals are never modified.
Export runs off the UI thread and shows progress. Cancellation stops before the
next output is published; completed copies remain, with **Saved** markers in the
list. A later error also retains earlier completed copies. After a process crash,
a hidden `.westfarthing-resize-*` staging directory may remain in the output
folder; it contains only generated copies, not originals. Review the output
folder before retrying a partially completed batch.

Preview without a display (JSON output, exit 0 when valid):

```sh
westfarthing resize-preview --width 1280 --height 720 --output /path/to/output -- /path/to/photo.jpg
westfarthing resize-preview --fill --format jpeg --quality 85 --width 800 --height 800 --output /path/to/output -- /path/to/photo.jpg
```

The CLI previews only and does not create files. Image export is confirmed in
the window. Closing Pufferfish leaves the tray's Owl session running. Closing
while busy requests cancellation; close again once it stops.

| Shortcut | Action |
| --- | --- |
| Ctrl+O | Select images |
| Ctrl+Enter | Preview |
| Ctrl+S | Confirm export |
| Ctrl+W | Close the resize window |
| F1 or Ctrl+? | Show help |

## Contributing

Bug reports, documentation improvements, translations, tests, and new tools are
welcome. Check the per-tool guides under `docs/` for current scope and Wayland
constraints. For a substantial new tool, discuss its scope in an issue first so
the provider choice and expected behavior are clear.

All current development goes directly to `dev`: commit and push there without
opening pull requests or creating feature branches. **Build and test** runs on
every push. Contributors without write access can send patches to
`@AdamMcIntosh` for review and application to `dev`. The protected release branch
`master` and its existing protections remain unchanged; releases are separate
from this development workflow.

### Development workflow

1. Clone the repository, or update your existing checkout. The upstream is
   [AdamMcIntosh/westfarthing](https://github.com/AdamMcIntosh/westfarthing).
2. Work on `dev`:

   ```sh
   git fetch origin
   git switch dev
   git pull --ff-only origin dev
   ```

3. Install the build dependencies above and run `bin/test` before changing code.
4. Implement one focused change, update documentation and translations, and add
   meaningful tests for new behavior or regressions.
5. Run the checks below. If you changed the UI, inspect the affected menu/window
   in dark and light themes, Danish, and Arabic.
6. Commit and push directly to `dev`. Describe the behavior and validation in
   your commit message; include screenshots in the documentation for visible
   changes. If you lack write access, provide a patch to the maintainer instead.
   Do not open a PR for `dev` during this development phase.

### Where to work

| Location | Responsibility |
| --- | --- |
| `src/utilities.{h,cpp}` | Utility registry, dependencies, asynchronous provider launches |
| `src/tray.{h,cpp}` | Tray actions, session status, and errors |
| `src/rename.{h,cpp}`, `src/Rename.qml` | Rename planning, journal/recovery, and preview window |
| `src/imageresizer.{h,cpp}`, `src/Resize.qml` | Image transforms, batch export, and preview window |
| `src/filepicker.h`, `src/portalfilepicker.*` | Abstract picker and desktop portal implementation |
| `src/backend.{h,cpp}` | Owl's idle inhibitor and timer |
| `src/Main.qml` | Owl's fallback window |
| `src/theme.*`, `src/translator.*` | Live theme and language handling |
| `src/i18n/*.json` | Translation catalogs |
| `tests/westfarthing_tests.cpp` | Backend, provider, catalog, CLI, and UI tests |
| `src/suiteregistry.{h,cpp}` | Full 30-tool catalog and live desktop-session readiness checks |
| `share/plugins/` | Native Omarchy Quickshell plugins (`westfarthing.bar`, `westfarthing.firefly`) |
| `docs/*.md` | Per-tool guides, capability boundaries, and setup notes |
| `.github/workflows/test.yml` | Arch-based build and test CI |

Prefer existing Omarchy capabilities where they cover the intended behavior.
Keep provider execution separate from UI and from the idle inhibitor. Use
argument arrays, asynchronous processes, and explicit errors. Preserve stable
action IDs and existing user configuration. Do not modify packaged Omarchy files.
Name new tools according to the [naming policy](docs/naming.md), with a plain
functional description in the UI.

Every translatable UI string belongs in `tr()` or `qsTr()` and in `src/i18n/en.json`.
Update Danish and Arabic where possible; missing translations fall back to English.
Keep proper names unchanged, preserve `%1` placeholders, and support RTL layout.

### Validation

```sh
bin/test
bin/test -V
git diff --check
```

`bin/test` builds before running CTest. Tests use temporary files, fake providers,
and a private D-Bus service; they must not manipulate the user's files, clipboard,
processes, or desktop idle settings. New tests must be registered with CTest so
both `bin/test` and CI run them.

For QML changes:

```sh
/usr/lib/qt6/bin/qmllint --unqualified disable src/*.qml
omarchy agent look app -- ./build/westfarthing
omarchy agent look app --theme catppuccin-latte --language da -- ./build/westfarthing
omarchy agent look app --language ar -- ./build/westfarthing
```

The current Qt lint tool can report `layoutDirection` on `QQmlApplication` despite
it working at runtime; the window test checks actual loading and QML warnings.

To preview the actual tray menu without opening it on the desktop:

```sh
omarchy agent look app --out /tmp/westfarthing-tray.png -- ./build/westfarthing --tray-preview /tmp/westfarthing-tray.png
```

Use the same theme/language options for tray previews. Check the generated images
for clipping, overlap, readable colors, and translated descriptions. A native
tray host may render menus differently, so also verify on the live desktop when
changing tray interactions.

### Reporting bugs

Include the steps to reproduce, expected and actual behavior, Omarchy and Qt
versions, and relevant terminal output or screenshots. For a missing integration,
include `westfarthing list --json`. Remove private text and file paths from logs
and screenshots before sharing them. Do not include credentials.

## License

See [LICENSE](LICENSE). Third-party tools retain their own licenses.
