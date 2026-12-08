# Albatross — Cross-Computer Input

Open **Albatross — Cross-Computer Input** from the launcher, Magpie, or the
tray's **Input** submenu, or run `westfarthing --input-share`.

Albatross configures and supervises [`lan-mouse`](https://github.com/feschber/lan-mouse)
for cross-computer mouse and keyboard sharing (*Mouse Without Borders* coverage)
on Hyprland/Wayland, with pinned SHA-256 DTLS certificate fingerprints and zero
background network listeners when idle.

## Provider selection on Hyprland / Wayland

`xdg-desktop-portal-hyprland` implements `Screenshot`, `ScreenCast`,
`GlobalShortcuts`, and `InputCapture`, **not** `RemoteDesktop`. As a result,
portal-only software-KVM receiver clients cannot inject remote pointer or
keyboard events on Hyprland.

Albatross targets **`lan-mouse`** (available in Arch's official `extra`
repository via `sudo pacman -S lan-mouse`) because it natively supports
wlroots/Hyprland `zwlr_virtual_pointer_manager_v1`, `zwp_virtual_keyboard_v1`,
`wlr-layer-shell` screen-edge barriers, and `InputCapture`, while speaking
encrypted DTLS over UDP across Linux, macOS, and Windows peers.

If `lan-mouse` is not installed yet, Albatross still opens so you can inspect
Wayland/portal readiness, edit and validate your directional peer profile, and
preview the generated TOML configuration before installing the package.

## Configuring peers and pinning DTLS fingerprints

1. Choose a **Local UDP listen port** (`1024`–`65535`, default `4242`) and an
   **Emergency cursor release chord** (`A + S + D + F`,
   `Left Ctrl + Left Shift + Esc`, or `Right Ctrl + Right Shift + Q`). Pressing
   the release chord returns keyboard and pointer control to the local desktop
   immediately.
2. Add up to **four directional peers** (`Left edge`, `Right edge`, `Top edge`,
   `Bottom edge` — at most one active peer per screen edge), entering each
   peer's RFC-1123 hostname or IPv4/IPv6 address, UDP port, and optional
   comma-separated fallback IPs.
3. Enter each active peer's **64-hex-digit SHA-256 DTLS certificate
   fingerprint** (colon-separated or plain hex). By default, Albatross refuses
   to start a session if any active peer lacks a pinned fingerprint.
4. For initial setup when you do not yet know a peer's fingerprint, you can
   enable **Temporary pairing discovery** for the current session only (this
   flag is never persisted as `true` on disk). When `lan-mouse` logs a peer's
   SHA-256 fingerprint during connection, Albatross surfaces a one-click
   **Pin `xx:xx:…`** button on the peer card that normalizes and pins the
   fingerprint into `[authorized_fingerprints]` and automatically turns off
   unverified pairing.

## Supervised session lifecycle and files

- **Zero startup listeners:** Westfarthing never opens UDP sockets at tray
  startup. `lan-mouse --daemon --config <runtime-toml>` runs only after you
  confirm **Review & start** (`Ctrl+Enter`).
- **Clean teardown:** Clicking **Disconnect**, closing the Albatross window, or
  quitting Westfarthing terminates the supervised `lan-mouse` child process.
  **Reconnect** restarts the daemon cleanly after updating peer settings or
  pinning a newly discovered fingerprint.
- **Scoped user files (`0600` owner-only permissions):**
  - Saved profile JSON: `$XDG_CONFIG_HOME/westfarthing/albatross.json`
    (never touches `~/.config/lan-mouse/config.toml`).
  - Ephemeral runtime TOML: `$XDG_STATE_HOME/westfarthing/albatross-lan-mouse.toml`.

## Headless check

Inspect provider availability, Wayland/Hyprland readiness, and profile validity
without a display:

```sh
westfarthing input-share-check --json
westfarthing input-share-check --json --config /path/to/albatross.json
```

Exits `0` when both `lan-mouse` is available and the profile validates cleanly,
and `1` otherwise.

## Scope and limitations

- Shares pointer and keyboard input over encrypted DTLS UDP; cross-computer
  clipboard sync, file drag-and-drop, and unattended system-wide login-screen
  sharing are outside this slice.
- Automated tests exercise profile/TOML validation, fingerprint pinning,
  reconnection, crash handling, headless CLI reporting, and real QML window
  workflows against an isolated fake `lan-mouse` executable; live multi-machine
  LAN testing requires installing `lan-mouse` on two hosts.

| Shortcut | Action |
| --- | --- |
| `Ctrl+N` | Add peer |
| `Ctrl+S` | Save profile |
| `Ctrl+Enter` | Review & start session |
| `Ctrl+R` | Refresh Wayland and provider readiness |
| `F1` | Show or hide keyboard shortcuts |
| `Ctrl+W` or `Escape` | Stop active session and close Albatross |
