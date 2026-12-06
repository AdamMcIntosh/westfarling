![Westfarthing toolbox](docs/toolbox.png)

# Westfarthing

A toolbar toolbox for Omarchy: **Awake**, **Color Picker**, **Text Extractor**, **Shortcut Guide**, and **App Launcher**.
Built in C++ and Qt Quick, with live Omarchy colors, window rounding, and language support. English, Danish, and Arabic are included.

The [PowerToys coverage roadmap](docs/powertoys-roadmap.md) maps all 31 current
utility groups to an Omarchy integration or a native implementation. Awake is
implemented today alongside four desktop integrations. Remaining capabilities
and gaps are documented separately.

Awake opens in the toolbar's system tray without an application window. Open its tray menu and choose **Start Awake** for 30 minutes, 1 hour, 2 hours, or indefinitely. The menu shows the session status and end time; **Stop Awake** releases the inhibitor and **Quit** stops the session and removes the tray icon. Timed sessions end automatically; an idle-service restart ends the session and reports an error in the menu and a notification. Reopening the launcher reuses the running tray instance.

Awake pauses Omarchy's automatic lock and screensaver through `org.freedesktop.ScreenSaver`. Manual lock and suspend remain available. It does not change power settings, the desktop's stay-awake toggle, or other applications' inhibitors. There is no autostart or separate display-off mode. It requires an Omarchy shell with the ScreenSaver D-Bus idle service. Quitting or a crash releases only this application's inhibitor.

If no system tray is available, Awake opens its window instead. You can also run `westfarthing --window` explicitly. In window mode, keep the window open for the session; closing it releases the inhibitor. These shortcuts apply to window mode:

| Key | Action |
| --- | --- |
| Space | Start or stop Awake |
| ? | Show shortcuts |
| Escape | Close shortcuts |
| Q | Quit and release Awake |

## Toolbox integrations

The tray's **Tools** section opens the existing desktop providers. Closing a tool
leaves Awake running. Color Picker copies a selected color; Text Extractor copies
OCR text from a selected region. Shortcut Guide opens the configured desktop
bindings; App Launcher toggles Omarchy's app drawer.

Missing executables are shown beside disabled actions. Dependencies are checked
again when the menu opens and at launch. Running providers cannot be launched
twice; failures appear as a notification and remain in the menu until dismissed.
Escape cancellation is handled by the provider; Color Picker's cancellation
code is recognized, and other unsuccessful exits are reported as failures. OCR languages follow `OMARCHY_OCR_LANGS` (default `eng`), and the matching
Tesseract language data must be installed. This release checks executables, not
OCR data or the health of the desktop session.

`westfarthing list --json` lists the four external integrations and missing
executables without needing a display. Availability means dependencies are on
PATH; it does not guarantee a running Omarchy shell. The `running` field describes
that invocation, not the already-running tray instance. Awake remains controlled
through its tray menu.

Explicit **Quit** ends Awake and closes provider processes started by this
instance. The four integrations are currently exposed in tray mode; `--window`
and the no-tray fallback retain the Awake window.

## Build and test

Dependencies: C++17 compiler, CMake, Qt 6 base (including Widgets)/declarative/SVG/Wayland, D-Bus, and a font such as DejaVu. Qt Test is used for verification. On Omarchy these development tools may already be installed.

```sh
bin/build
bin/test
cmake --install build --prefix ~/.local
```

Open **Westfarthing** from the app launcher, or run `westfarthing`.

Tests use a private D-Bus session and a fake idle service, covering release, expiration, cancellation, duplicate starts, missing services, service restarts, keyboard interaction, theme updates, and translation catalogs. They do not change desktop idle behavior.

The project is not yet published or packaged. CI installs bootstrap dependencies directly until an omarchy-pkgs recipe exists.
