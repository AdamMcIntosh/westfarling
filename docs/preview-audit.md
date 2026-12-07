# Preview and thumbnail audit

Audited 2026-12-06 (America/Detroit) using synthetic local files on the development
desktop. These are observed fixture results, not universal format guarantees.
Strata 1.2.2 supplies its own Space preview and thumbnails; Lynx uses Sushi 51.2.
LibreOffice Fresh 26.8.3, mpv 0.42.0, and GStreamer 1.28.9 were installed.

## Results

“Content” means a visible thumbnail derived from file contents; “icon” means a
generic file/type icon. Media rows verify visible frames, duration, and controls,
not seeking, audio output, or full playback. GIF animation was not certified.

| Fixture | Strata Space preview | Strata thumbnail | Sushi through Lynx |
| --- | --- | --- | --- |
| UTF-8 plain text | Text including Japanese | Icon | Text |
| Markdown | Rendered heading, list, table | Icon | Highlighted source |
| Static HTML | Rendered; notice that unsupported/active content was omitted | Icon | Rendered |
| SVG | Shapes and text | Content | Rendered |
| PNG, JPEG, static WebP, BMP | Image | Content | Image |
| Two-frame GIF | Frame and Play control | Content | Frame displayed |
| One-page PDF | Page | Content | Page |
| Silent PCM WAV | Media controls and duration | Icon | Media controls and duration after codecs installed |
| Silent H.264 MP4 | Frame, controls, duration | Content | Frame, controls, duration after codecs installed |
| Minimal hand-built DOCX | Preview unavailable; sandboxed renderer failed | Icon | Converted page |
| Minimal ODT | Document text | Icon | Converted page |
| LibreOffice-exported DOCX | Document text | Icon | Converted page |
| Corrupt PNG | Preview unavailable | Type icon | Preview Failed; decode error |
| Corrupt PDF | Preview unavailable | Type icon | Preview Failed; damaged document |
| Unknown binary | Metadata-only notice | Icon | File metadata |
| 2.16 MB text | Text; explicit first-1-MB limit | Icon | Text displayed; full-file coverage not checked |

The two DOCX results show a compatibility difference, not general DOCX failure.
The HTML fixture contains no scripts or remote resources; this audit does not
certify HTML sanitization. Corrupt-file errors remained visible provider errors.

Sushi initially showed media controls without usable video/duration. Installing
`gst-plugins-good` and `gst-libav` fixed those fixtures. The standard
[dependency setup](dependencies.md) now includes these alongside GStreamer base
plugins, LibreOffice, Sushi, and mpv. mpv also decoded 12 frames of the MP4 using
null audio/video outputs. No MIME associations were changed.

## Reproduce

Create a new disposable directory (the generator refuses an existing destination):

```sh
python3 tests/manual/preview-fixtures.py /tmp/westfarthing-preview-audit
```

The [generator](../tests/manual/preview-fixtures.py) uses Python's standard library.
Optional ImageMagick and FFmpeg add image/video fixtures; LibreOffice produces a
second DOCX using a disposable profile. With all three available it creates 19
fixtures and a SHA-256/size manifest. Audio/video are silent; user documents are
never read. This is a manual diagnostic tool, not a CI viewer test.

Open the directory in Strata, inspect thumbnails, then explicitly use Space for
each preview. Launch Lynx with the fixture paths and use Sushi's arrow navigation.
Visually inspect rendered results: successful D-Bus delivery alone is insufficient.
Use the normal desktop bus for live tests; keep fake-provider CI on its isolated
bus. Close only test-owned windows and leave the existing tray session intact.
Record provider versions and verify manifest hashes afterward.

One initial Sushi service run ended with SIGKILL, without a core dump or an
established cause. Subsequent shorter batches completed. This is not evidence of
a decoder segfault or a verified fix for that termination.

## Remaining coverage

Spreadsheets, presentations, legacy Office formats, complex document layout,
RAW/HEIC/AVIF, animated WebP, multipage/encrypted PDF, network files, seeking,
hardware decoding, and audible output remain untested. Extend fixtures for these
before choosing a new preview handler. Common formats already have providers;
this audit does not justify duplicating their decoders. Strata already supplies
rendered Markdown where Sushi shows source.

References: [Strata 1.2.2 preview sandbox](https://github.com/lgse/strata/blob/v1.2.2/docs/preview-sandbox.md)
and [Sushi 51.2](https://github.com/GNOME/sushi/tree/51.2).
