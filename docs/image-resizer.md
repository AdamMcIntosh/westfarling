# Pufferfish — Image Resizer

![Pufferfish resize preview](resize.png)

Open **Pufferfish — Image Resizer** from the launcher, bar widget, or tray, or
run:

```sh
westfarthing --resize
westfarthing --resize /path/to/photo.jpg /path/to/drawing.png
```

## Resizing workflow

1. Select or drop static **PNG**, **JPEG**, or **BMP** images (up to `500`
   files, `256 MiB` and `32 MP` per image, target dimensions `1`–`16384` px).
2. Choose an existing local **Output folder** through the desktop portal.
3. Choose **Fit inside** (preserves the full image's aspect ratio within the
   target bounds) or **Fill / center crop** (crops the center to exact target
   dimensions), and choose **PNG** or **JPEG** output (with JPEG quality
   `1`–`100`).
4. Click **Preview** (`Ctrl+Enter`) to inspect thumbnails, output dimensions,
   destination paths, and validation checks, then click **Export copies…**
   (`Ctrl+S`) and confirm.

## Non-destructive export guarantees

- **Originals untouched:** Outputs are written as new files named
  `original-WIDTHxHEIGHT.png` or `.jpg` using actual resulting dimensions.
  Duplicate or already-existing output paths block export.
- **EXIF & transparency:** EXIF orientation is applied before resizing. PNG
  preserves alpha transparency; JPEG composites transparency over white.
- **Atomic publication & cancellation:** Sources are fingerprinted at preview
  and re-verified at export. Each copy is encoded inside a temporary staging
  directory and published via atomic no-replace rename off the UI thread.
  Cancelling stops before the next file is published while keeping completed
  copies.

## Headless preview

Preview output dimensions and target paths without a display (JSON on stdout,
exit `0` when valid):

```sh
westfarthing resize-preview --width 1280 --height 720 --output /path/to/output -- /path/to/photo.jpg
westfarthing resize-preview --fill --format jpeg --quality 85 --width 800 --height 800 --output /path/to/output -- /path/to/photo.jpg
```

The CLI previews only and creates no files.

| Shortcut | Action |
| --- | --- |
| `Ctrl+O` | Select images |
| `Ctrl+Enter` | Preview resized copies |
| `Ctrl+S` | Confirm export |
| `F1` or `Ctrl+?` | Show or hide keyboard shortcuts |
| `Ctrl+W` | Close Pufferfish |
