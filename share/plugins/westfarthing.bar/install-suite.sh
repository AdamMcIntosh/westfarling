#!/usr/bin/env bash
# Guided installer for the 30-tool Westfarthing C++ / Qt 6 desktop suite when
# westfarthing.bar was installed standalone from the Omarchy Plugin Marketplace.
set -euo pipefail

readonly WESTFARTHING_REPO="https://github.com/AdamMcIntosh/westfarthing.git"

pause_before_exit() {
  local code="${1:-0}"
  if [[ -t 0 && -t 1 ]]; then
    echo
    read -r -p "Press Enter to close this window..." _ || true
  fi
  exit "$code"
}

confirm_step() {
  local prompt="$1"
  if command -v gum >/dev/null 2>&1 && [[ -t 0 && -t 1 ]]; then
    gum confirm "$prompt"
    return $?
  fi
  local reply=""
  read -r -p "$prompt [Y/n] " reply || return 1
  [[ -z "$reply" || "$reply" =~ ^[Yy]$ ]]
}

confirm_opt_in() {
  local prompt="$1"
  if command -v gum >/dev/null 2>&1 && [[ -t 0 && -t 1 ]]; then
    gum confirm --default=false "$prompt"
    return $?
  fi
  local reply=""
  read -r -p "$prompt [y/N] " reply || return 1
  [[ "$reply" =~ ^[Yy]$ ]]
}

echo "============================================================"
echo "  Westfarthing Desktop Suite Installer (30 utilities)"
echo "============================================================"
echo

if command -v westfarthing >/dev/null 2>&1 || [[ -x "$HOME/.local/bin/westfarthing" ]]; then
  echo "Westfarthing is already installed on this machine."
  echo "Reopen the Westfarthing bar popup or press Super+Space to launch tools."
  pause_before_exit 0
fi

if pacman -Si westfarthing >/dev/null 2>&1; then
  echo "Found official 'westfarthing' package in your configured repositories."
  echo "This installs the 30 utilities, app launcher entries, vector icons,"
  echo "Fox shell hook, and Strata actions (no shell plugins or dock pins are"
  echo "modified unless you opt in separately afterward)."
  echo
  if ! confirm_step "Install the westfarthing package now?"; then
    echo "Cancelled."
    pause_before_exit 0
  fi
  omarchy-pkg-add westfarthing || pause_before_exit 1
else
  echo "The prebuilt 'westfarthing' package is not yet in your configured pacman"
  echo "repositories. This installer will:"
  echo "  1. Ensure required Arch build & Qt 6 packages are installed."
  echo "  2. Fetch and check out pinned commit 729df5cdebc5 in detached mode."
  echo "  3. Build and install the 30 utilities, app launchers, and vector icons"
  echo "     under ~/.local (without modifying shell plugins or your dock)."
  echo
  if ! confirm_step "Build and install Westfarthing into ~/.local now?"; then
    echo "Cancelled."
    pause_before_exit 0
  fi

  omarchy-pkg-add \
    base-devel cmake git python python-gobject \
    qt6-base qt6-declarative qt6-multimedia qt6-svg qt6-wayland \
    xdg-desktop-portal || pause_before_exit 1

  cache_base="${XDG_CACHE_HOME:-$HOME/.cache}"
  mkdir -p "$cache_base"
  work_dir="$(mktemp -d "$cache_base/westfarthing-suite-build.XXXXXX")"
  cleanup() {
    rm -rf "$work_dir"
  }
  trap cleanup EXIT

  src_dir="$work_dir/src"
  build_dir="$work_dir/build"
  mkdir -p "$src_dir"

  echo
  echo "Fetching, verifying, compiling, and installing pinned Westfarthing source..."
  if ! (
    git init -q "$src_dir" &&
    git -C "$src_dir" remote add origin "$WESTFARTHING_REPO" &&
    git -C "$src_dir" fetch --depth 1 origin 729df5cdebc53612c6513a6711089511f0aa8f09 &&
    git -C "$src_dir" checkout --detach 729df5cdebc53612c6513a6711089511f0aa8f09 &&
    cmake -S "$src_dir" -B "$build_dir" -DCMAKE_BUILD_TYPE=Release -DWESTFARTHING_RUN_DESKTOP_SETUP=OFF &&
    cmake --build "$build_dir" --target westfarthing -j "$(nproc)" &&
    cmake --install "$build_dir" --prefix "$HOME/.local"
  ); then
    echo "Build or installation failed." >&2
    pause_before_exit 1
  fi
fi

setup_helper=""
if [[ -x "$HOME/.local/share/westfarthing/setup-desktop" ]]; then
  setup_helper="$HOME/.local/share/westfarthing/setup-desktop"
elif [[ -x "/usr/share/westfarthing/setup-desktop" ]]; then
  setup_helper="/usr/share/westfarthing/setup-desktop"
fi

if [[ -n "$setup_helper" ]]; then
  echo
  echo "Optional Firefly desktop integration (separate opt-in):"
  echo "  - Installs and enables the 'westfarthing.firefly' app-drawer shell service"
  echo "    under ~/.config/omarchy/plugins/westfarthing.firefly (preserving any"
  echo "    existing Firefly files without overwriting them)."
  echo "  - Pins the Firefly app-drawer shortcut once to your Omarchy dock."
  echo
  if confirm_opt_in "Enable optional Firefly shell service and dock pin?"; then
    "$setup_helper" || echo "Note: optional Firefly desktop setup did not complete." >&2
  else
    echo "Skipped optional Firefly shell service and dock pin."
  fi
fi

echo
echo "Westfarthing (30 utilities) is installed!"
echo "Click the Owl icon on your Omarchy bar to launch any tool or Magpie."
pause_before_exit 0
