# Runtime dependencies

Westfarthing's default installation includes LibreOffice and mpv. They are
required runtime dependencies, not first-launch downloads. LibreOffice supports
Office document handling and Sushi's Office preview conversion; mpv supplies an
MP4-capable player. Installing either does not change file associations.

| Requirement | Arch package | Existing installation |
| --- | --- | --- |
| Office suite | `libreoffice` virtual dependency; source setup installs `libreoffice-fresh` | Native Fresh or Still satisfies the requirement |
| Live capture and video frames | `qt6-multimedia` (Qt FFmpeg backend); session PipeWire and ScreenCast portal | Hummingbird and Dragonfly start sharing only on request |
| MP4 player | `mpv` | Reused when installed |
| Lynx preview provider | `sushi` | Reused when installed |
| Media demuxers/decoders | `gst-plugins-base`, `gst-plugins-good`, `gst-libav` | Only missing packages installed |

On the audited Arch system, there is no separate `gtk4-media-gstreamer` package.
The missing components were `gst-plugins-good` and `gst-libav`. An installed
standalone player does not supply Sushi's GStreamer codecs.

## Source installations

Run this from a terminal before the build/install steps:

```sh
bin/setup-dependencies
```

It checks dependencies through `pacman -T`, then calls `omarchy pkg add` only for
missing packages. Omarchy handles any privilege prompt. Repeating setup does not
reinstall satisfied dependencies or replace LibreOffice Still with Fresh. A failed
package transaction or unsatisfied post-install check makes the command fail.

To inspect without installing anything:

```sh
bin/setup-dependencies --check
```

This returns 0 when ready and 1 when packages are missing. Other package-manager
errors retain their nonzero exit codes. Build dependencies remain listed in the
[README](../README.md#requirements). Strata is installed separately from its trusted
upstream distribution; this helper does not download Strata binaries.

## Omarchy packages

The authoritative package recipe is in
the existing [omarchy-pkgs submission branch](https://github.com/AdamMcIntosh/omarchy-pkgs/tree/add-westfarthing/pkgbuilds/westfarthing).
The existing [package submission](https://github.com/omacom/omarchy-pkgs/pull/4986)
includes the Office/media requirements. The new development dependency
`qt6-multimedia` must also be added to that recipe before publishing a release
containing Hummingbird or Dragonfly. Once published, installing the package
lets pacman resolve missing dependencies automatically. A development commit does
not publish that package or upgrade an existing release installation.

The source helper is a bootstrap while that submission is pending; keep its
runtime provider list aligned with the recipe. The fake-manager test checks
already-installed providers, missing Office/player installation, repeatability,
query failures, installation failures, and post-install validation. It never
installs software during CI.

Westfarthing's GUI and `cmake --install` do not invoke a privileged installer.
Package builds remain suitable for chroots and offline image assembly. Existing
file-manager defaults, portals, and MIME associations remain unchanged. Sushi's
Open action still uses the user's existing association; mpv is available for
explicit playback without forcing it to become the desktop default.
