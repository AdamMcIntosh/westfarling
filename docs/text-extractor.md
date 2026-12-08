# Raven — Text Extractor

Open **Raven — Text Extractor** from the launcher or tray, or run
`westfarthing --ocr` (`westfarthing --ocr /path/to/image.png` preloads an image).

## OCR language checks and extraction

Raven inspects installed Tesseract language packs (`tesseract --list-langs`) and
compares them with `OMARCHY_OCR_LANGS` (default `eng`). Missing language packs
are reported directly in the window so you can select an installed language or
install the corresponding `tesseract-data-*` package.

Three extraction flows are available:

- **Capture screenshot** opens the desktop screenshot portal (`org.freedesktop.portal.Screenshot`)
  and runs Tesseract off the UI thread into Raven's editable text area without
  overwriting your clipboard.
- **Open image** (`Ctrl+O`) decodes a local static PNG, JPEG, or BMP file (up to
  32 MiB and 32 million pixels, with EXIF orientation applied) and pipes a
  normalized PNG to `tesseract stdin stdout`.
- **Quick region to clipboard** runs Omarchy's native frozen-screen region
  selector (`omarchy capture text`), which copies recognized text directly to
  the Wayland clipboard.

Review or edit the recognized text in the buffer, then choose **Copy text**
(`Ctrl+Shift+C`) to place the full buffer on the clipboard. Normal selection
copying (`Ctrl+C`) works inside the text editor as usual.

## Headless commands

Check OCR language readiness or extract text from an image without a display:

```sh
westfarthing ocr-check --json
westfarthing ocr-check --lang eng+dan --json
westfarthing ocr --lang eng --json -- /path/to/image.png
```

## Scope and limitations

- Static PNG, JPEG, and BMP files up to 32 MiB and 32 million pixels are
  accepted for workspace and CLI extraction; PDFs and multi-frame images are
  outside this slice.
- OCR processes run asynchronously with cancellation and a 30-second timeout.
- Capture via the desktop screenshot portal may leave a portal-managed file on
  disk; Raven itself writes no temporary image files.

| Shortcut | Action |
| --- | --- |
| `Ctrl+O` | Open image |
| `Ctrl+Shift+C` | Copy full extracted text |
| `F1` | Show help |
| `Ctrl+W` or `Escape` | Close Raven |
