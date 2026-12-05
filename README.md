![Westfarthing Awake](docs/awake.png)

# Westfarthing

A small collection of desktop utilities for Omarchy, starting with **Awake**.
Built in C++ and Qt Quick, with live Omarchy colors, window rounding, and language support. English, Danish, and Arabic are included.

Choose 30 minutes, 1 hour, 2 hours, or indefinitely, then press **Start Awake**. Keep the window open (it can be on another workspace). Stopping, closing, or a crash releases only this application's idle inhibitor. Timed sessions end automatically; an idle-service restart ends the session and shows an error.

Awake pauses Omarchy's automatic lock and screensaver through `org.freedesktop.ScreenSaver`. Manual lock and suspend remain available. It does not change power settings, the desktop's stay-awake toggle, or other applications' inhibitors. This first version has no tray mode, autostart, or separate display-off mode. It requires an Omarchy shell with the ScreenSaver D-Bus idle service; an unavailable service is reported in the window.

| Key | Action |
| --- | --- |
| Space | Start or stop Awake |
| ? | Show shortcuts |
| Escape | Close shortcuts |
| Q | Quit and release Awake |

## Build and test

Dependencies: C++17 compiler, CMake, Qt 6 base/declarative/SVG/Wayland, D-Bus, and a font such as DejaVu. Qt Test is used for verification. On Omarchy these development tools may already be installed.

```sh
bin/build
bin/test
cmake --install build --prefix ~/.local
```

Open **Westfarthing** from the app launcher, or run `westfarthing`.

Tests use a private D-Bus session and a fake idle service, covering release, expiration, cancellation, duplicate starts, missing services, service restarts, keyboard interaction, theme updates, and translation catalogs. They do not change desktop idle behavior.

The project is not yet published or packaged. CI installs bootstrap dependencies directly until an omarchy-pkgs recipe exists.
