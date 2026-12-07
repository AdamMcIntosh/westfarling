# Mantis — Screen Ruler

Open **Mantis — Screen Ruler** from the app launcher, the Westfarthing tray,
or run `westfarthing --ruler`.

1. Choose **Capture screen** and complete the desktop screenshot dialog, or
   **Open image** to select an existing local screenshot.
2. Drag between two points. Mantis reports the top-left of their bounding box,
   width, height and diagonal distance in **source-image pixels**.
3. Choose Fit, 100%, 200% or 400%. At larger zoom levels use the scrollbars to pan.
   Measurements retain their original pixel coordinates when zoom changes.
4. **Copy measurement** copies the numeric result only. **Clear measurement**
   resets the selection; **Clear image** releases this tool's image copy.

Ctrl+O opens an image, Ctrl+C copies a measurement, and Escape closes the window.
Only explicit copying changes the clipboard. No capture happens at startup.

## Coordinates and limits

Coordinates start at the decoded image's top-left. Endpoints round to the nearest
pixel boundary and clamp to the image. Width and height are absolute endpoint
differences: the interval from 0 to 10 measures 10 pixels, not 11. Distance is the
Euclidean diagonal. Reversed drags work the same way.

This is a **frozen-image measurement tool**, not a live desktop overlay. Automatic
edge detection remains unimplemented. Image pixels are not millimetres or logical
desktop coordinates. The screenshot provider may resample a mixed-scale desktop;
select one monitor/region for reliable source-pixel measurements. Rotation and
EXIF orientation are reflected in the decoded image, not guessed from the monitor.

PNG, JPEG and BMP inputs are bounded to 32 MiB and 32 million decoded pixels.
Animated inputs are rejected. Loading happens off the UI thread; cancellation
discards the result after the bounded decoder finishes. Failed or cancelled loads
preserve the previous image and measurement. The displayed image is an in-memory
snapshot, so changing its original file does not change a measurement underneath you.

Capture uses the [XDG Screenshot portal](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Screenshot.html)
with the interactive hint. Region selection depends on the installed provider;
a screenshot is not proof of native-resolution or per-monitor metadata.
Portal errors, cancellation, restart and a two-minute response timeout are reported.
Mantis does not delete portal-owned files: the portal may retain its own screenshot
on disk. Mantis does not persist captures, measurements, or history itself.

## Validation

The automated suite checks reversed/clamped/non-finite coordinates, exact pixel
intervals, asynchronous decoding, invalid inputs, cancellation, clipboard output
on the offscreen Qt platform, and an actual QML drag at Fit and 200% zoom. An
isolated D-Bus portal fixture checks successful URI handoff, interactive requests,
cancellation, unsupported URIs and unavailable providers. Desktop-provider region
selection and mixed-DPI capture accuracy still need live acceptance checks.
