# Dragonfly — Presentation Tools

Open **Dragonfly — Presentation Tools** from the launcher or tray, or run
`westfarthing --present [image.png]`.

Dragonfly presents a frozen snapshot or an experimental live shared source inside
its own dedicated presentation studio window, with vector drawing tools and zoom. It **does not**
draw directly over desktop applications, install a compositor-wide input overlay,
forward clicks or keys to the shared window, or record audio or video.

## Choose a source

- **Live share** opens the desktop's ScreenCast source-selection dialog.
  Move Dragonfly onto another monitor or choose a single application window (when
  offered by your portal) to avoid a repeating mirror effect.
- **Capture image** requests one interactive screenshot through the desktop
  screenshot portal.
- **Open image** (`Ctrl+O`) loads a static local PNG, JPEG, or BMP file up to
  32 MiB and 32 million pixels.

Nothing is captured on startup unless an explicit image path is passed to `westfarthing --present`.

## Annotate, zoom, and pan

- **Tools**: **Pen** (`P`), **Highlighter** (`H`, translucent wide marker),
  **Arrow** (`A`), **Line** (`L`), **Rectangle** (`R`), and **Pan** (`M`).
- **Style**: five high-contrast preset colors (`1`–`5`) and three stroke widths
  (**Thin**, **Medium**, **Thick**).
- **History**: **Undo** (`Ctrl+Z`), **Redo** (`Ctrl+Shift+Z`), and
  **Clear drawings** (`Ctrl+L`). Up to 500 strokes and 4,096 points per freehand
  stroke are retained in memory.
- **Zoom**: **Fit**, **100%**, **150%**, **200%**, and **400%** (`Ctrl++`,
  `Ctrl+-`, `Ctrl+0`). Use **Pan** (`M`) or the scrollbars to move around a
  zoomed view.

All strokes are stored in **source-image pixel coordinates** and clamped to the
decoded frame boundaries:

- Drawings stay locked to the same source pixels when zooming or resizing the
  presentation window.
- During live sharing, new video frames with the **same** pixel dimensions keep
  existing drawings and any in-progress stroke intact underneath the overlay.
- **Freeze** (`Space` while live) stops screen sharing and keeps both the last
  captured frame and your drawings.
- If a live source changes pixel dimensions, or if you open/capture a new frozen
  image, drawings are cleared automatically so annotations never land on the
  wrong region of the new frame.
- **Stop and clear** (or closing the window) cancels pending file loads and
  portal screenshot requests, stops screen sharing, discards late decoded video
  frames, and clears both the image and all drawings.

| Shortcut | Action |
| --- | --- |
| `P` / `H` / `A` / `L` / `R` / `M` | Pen, Highlighter, Arrow, Line, Rectangle, Pan |
| `1`–`5` | Select annotation color |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / Redo |
| `Ctrl+L` | Clear drawings |
| `Ctrl++` / `Ctrl+-` / `Ctrl+0` | Zoom in, zoom out, or Fit |
| `Space` | Freeze live sharing |
| `Ctrl+O` | Open image |
| `?` or `F1` | Show help |
| `Q` or `Escape` | Close Dragonfly |

## Live capture requirements and scope

Dragonfly shares Hummingbird's bounded capture pipeline (`QScreenCapture`,
`QMediaCaptureSession`, `QVideoSink`, off-thread frame decoding throttled to 10
frames/second and 32 million pixels, and a two-minute initial-frame timeout)
through isolated `image://dragonfly` and `image://dragonfly-ink` providers so
both tools can run in the same process without colliding.

Live Wayland capture remains [experimental in Qt Multimedia](https://doc.qt.io/qt-6/qscreencapture.html)
and requires Qt's FFmpeg backend (`qt6-multimedia`), PipeWire, and a working
ScreenCast portal. As noted in the [dependency guide](dependencies.md), the
external `omarchy-pkgs` recipe still needs `qt6-multimedia` before publishing a
release containing Hummingbird or Dragonfly. Dragonfly writes nothing to disk;
the screenshot portal may retain its own temporary file when **Capture image**
is used.

Direct drawing over live desktop applications, compositor-zoom coordination,
countdown/break timers, and screen recording are separate capabilities and are
not part of this slice.

## Validation

Automated tests (`presentationtools_tests`) cover image-provider isolation from
Hummingbird, pen/highlighter/rectangle/arrow/line rendering, zero-length click
filtering, boundary clamping, undo/redo/clear, preservation of drawings across
same-size live frames and **Freeze**, automatic annotation clearing on source
dimension changes and new image loads, late-frame cancellation on **Stop and
clear**, and real QML mouse/keyboard interaction (drawing, undo, redo, zoom,
pan mode, and clean shutdown without QML warnings). Basic live desktop sharing
was user-verified in Hummingbird on 2026-12-07; live interactive desktop checks
for Dragonfly, multi-monitor/mixed-DPI scaling, and portal recovery remain open.
