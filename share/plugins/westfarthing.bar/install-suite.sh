#!/usr/bin/env bash
# Guided installer for the 30-tool Westfarthing C++ / Qt 6 desktop suite when
# westfarthing.bar was installed standalone from the Omarchy Plugin Marketplace.
set -euo pipefail

readonly WESTFARTHING_REPO="https://github.com/AdamMcIntosh/westfarthing.git"
readonly WESTFARTHING_COMMIT="c1578d6aa8b06646c05fe0bb555230dfc0961137"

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

install_packages() {
  if command -v omarchy-pkg-add >/dev/null 2>&1; then
    omarchy-pkg-add "$@"
  else
    sudo pacman -S --needed "$@"
  fi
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
  echo "This installs all 30 utilities, app launcher icons, Fox shell hook,"
  echo "Strata actions, and Firefly app-drawer integration."
  echo
  if ! confirm_step "Install the westfarthing package now?"; then
    echo "Cancelled."
    pause_before_exit 0
  fi
  install_packages westfarthing || pause_before_exit 1
else
  echo "The prebuilt 'westfarthing' package is not yet in your configured pacman"
  echo "repositories. This installer will:"
  echo "  1. Ensure required Arch build & Qt 6 packages are installed."
  echo "  2. Fetch pinned Westfarthing commit ${WESTFARTHING_COMMIT:0:12} in detached mode."
  echo "  3. Build and install all 30 utilities and vector icons under ~/.local."
  echo
  if ! confirm_step "Build and install Westfarthing into ~/.local now?"; then
    echo "Cancelled."
    pause_before_exit 0
  fi

  install_packages \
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
  echo "Fetching pinned Westfarthing source ($WESTFARTHING_COMMIT)..."
  git init -q "$src_dir"
  git -C "$src_dir" remote add origin "$WESTFARTHING_REPO"
  git -C "$src_dir" fetch --depth 1 origin "$WESTFARTHING_COMMIT" || pause_before_exit 1
  git -C "$src_dir" checkout --detach -q "$WESTFARTHING_COMMIT" || pause_before_exit 1

  actual_commit="$(git -C "$src_dir" rev-parse HEAD)"
  if [[ "$actual_commit" != "$WESTFARTHING_COMMIT" ]]; then
    echo "Error: commit mismatch (expected $WESTFARTHING_COMMIT, got $actual_commit)." >&2
    pause_before_exit 1
  fi

  echo "Configuring and compiling Westfarthing..."
  cmake -S "$src_dir" -B "$build_dir" -DCMAKE_BUILD_TYPE=Release || pause_before_exit 1
  cmake --build "$build_dir" --target westfarthing -j "$(nproc)" || pause_before_exit 1

  echo "Installing Westfarthing into $HOME/.local..."
  cmake --install "$build_dir" --prefix "$HOME/.local" || pause_before_exit 1
fi

echo
echo "Westfarthing (30 utilities) is installed!"
echo "Click the Owl icon on your Omarchy bar to launch any tool or Magpie."
pause_before_exit 0
