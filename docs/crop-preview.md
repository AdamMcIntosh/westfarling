# Hummingbird — Crop Preview

Open **Hummingbird — Crop Preview** from the launcher or tray, or run
`westfarthing --crop`. It provides a frozen crop viewer and an experimental live
screen-sharing path. Neither mode forwards input to the source application.

## Choose and crop a source

- **Open image** uses the file portal and accepts the same bounded PNG/JPEG/BMP
  snapshots as [Mantis](screen-ruler.md).
- **Capture image** requests one screenshot through the desktop portal.
- **Start live sharing** opens the desktop's source-selection dialog. Select one
  of the sources the provider offers; Westfarthing cannot silently choose a
  Wayland screen or promise that individual-window sharing is available.

Drag a rectangle in the editor, then choose **Open crop preview**. Resize the
preview window to enlarge or reduce the crop. Pixel coordinates are relative to
the decoded source; zoom never changes the selected rectangle. Reversed drags and
image-boundary clamping are supported. If the live source changes dimensions,
the crop is cleared rather than applied to the wrong part of the new frame.

Move the editor and preview away from the shared area to avoid a repeating
mirror effect. A second monitor or provider-supported window source helps.

## Stop and freeze

**Freeze** ends sharing and retains the most recent frame. **Stop and clear** ends
sharing and releases images held by the tool. Closing the preview freezes sharing;
closing the editor stops and clears it. The preview labels its state as LIVE or
FROZEN. Capture does not start automatically and nothing is recorded to disk.
The screenshot portal may retain its own files, as described in Mantis's guide.

Opening files is asynchronous. Stop discards late image loads and late live-frame
decodes. An ended or failed live session leaves the last frame visibly frozen;
a new sharing session clears the previous source and crop before selection.

## Live capture requirements and limitations

The implementation uses Qt Multimedia's FFmpeg backend, `QScreenCapture`,
`QMediaCaptureSession` and `QVideoSink`. [Qt documents Wayland capture as
experimental](https://doc.qt.io/qt-6/qscreencapture.html), with source selection
through a desktop dialog and a dependency on PipeWire and the ScreenCast portal.
`qt6-multimedia` is now a build/runtime dependency and is included in source
bootstrap and CI. The external package recipe needs that dependency before a
release containing this tool is published.

Decoded updates are throttled to at most 10 per second, one conversion at a time,
with a 32-million-source-pixel ceiling. Conversion runs off the UI thread. A static
source may legitimately emit no new frames; absence of updates after the first
frame is not by itself an error. Initial selection/capture times out after two
minutes without a frame. Portal denial, unavailable capture and decoder errors
are displayed in the editor. Stop terminates this tool's capture session only.

No global shortcut, always-on-top promise, input forwarding, window reparenting,
audio, recording, or saved crop profiles are provided in this slice. Desktop
capture scaling is provider-dependent. A cropped video is not an interactive app.

## Acceptance

Tests cover crop geometry, same-size frame replacement, changed-size invalidation,
zero-area crops, frozen/clear behavior, synthetic video-frame decoding, late-frame
cancellation, file loading and cancellation, and a real
QML drag followed by a rendered crop whose center pixel is checked. Screenshot
portal lifecycle behavior is covered by Mantis's isolated provider fixture.

Live portal selection, dynamic-frame updates and sharing shutdown still require
an interactive acceptance check on the target desktop. They are not claimed as
verified by the frozen-image tests. Dragonfly's live presentation integration
should build on that acceptance result.
