#!/bin/bash
# Fake package manager tests: never install software or request privileges.
set -euo pipefail
script=$(realpath "$1")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
export WESTFARTHING_TEST_PACKAGES="$work/packages"
export WESTFARTHING_TEST_CALLS="$work/calls"
export WESTFARTHING_TEST_INSTALL_FAIL=0
export WESTFARTHING_TEST_QUERY_FAIL=0
export WESTFARTHING_TEST_NO_INSTALL=0
mkdir "$work/bin"
cat > "$work/bin/pacman" <<'FAKE'
#!/bin/bash
[[ $1 == -T && $2 == -- ]] || exit 2
(( WESTFARTHING_TEST_QUERY_FAIL == 0 )) || exit "$WESTFARTHING_TEST_QUERY_FAIL"
shift 2
status=0
for requirement in "$@"; do
  if ! grep -Fxq -- "$requirement" "$WESTFARTHING_TEST_PACKAGES"; then status=127; fi
done
exit "$status"
FAKE
cat > "$work/bin/omarchy" <<'FAKE'
#!/bin/bash
printf '%s\n' "$@" > "$WESTFARTHING_TEST_CALLS"
[[ $1 == pkg && $2 == add ]] || exit 2
(( WESTFARTHING_TEST_INSTALL_FAIL == 0 )) || exit "$WESTFARTHING_TEST_INSTALL_FAIL"
(( WESTFARTHING_TEST_NO_INSTALL == 0 )) || exit 0
shift 2
for package in "$@"; do
  [[ $package != libreoffice-fresh ]] || package=libreoffice
  printf '%s\n' "$package" >> "$WESTFARTHING_TEST_PACKAGES"
done
FAKE
chmod +x "$work/bin/pacman" "$work/bin/omarchy"
export PATH="$work/bin:$PATH"
expect_failure() {
  local expected=$1 status=0
  shift
  "$@" > "$work/output" 2>&1 || status=$?
  [[ $status == "$expected" ]] || { cat "$work/output"; printf 'Expected exit %s, got %s\n' "$expected" "$status" >&2; exit 1; }
}
# LibreOffice's virtual provides covers either Fresh or Still: no reinstall.
printf '%s\n' libreoffice mpv sushi gst-plugins-base gst-plugins-good gst-libav qt6-multimedia > "$WESTFARTHING_TEST_PACKAGES"
"$script" --check
"$script"
[[ ! -e $WESTFARTHING_TEST_CALLS ]]
# Missing Office/player installs only those two, in a single provider call.
printf '%s\n' sushi gst-plugins-base gst-plugins-good gst-libav qt6-multimedia > "$WESTFARTHING_TEST_PACKAGES"
expect_failure 1 "$script" --check
[[ ! -e $WESTFARTHING_TEST_CALLS ]]
"$script"
printf '%s\n' pkg add libreoffice-fresh mpv > "$work/expected"
cmp "$work/expected" "$WESTFARTHING_TEST_CALLS"
rm "$WESTFARTHING_TEST_CALLS"
"$script"
[[ ! -e $WESTFARTHING_TEST_CALLS ]]
# Package-manager failures cannot be mistaken for a successful setup.
: > "$WESTFARTHING_TEST_PACKAGES"
export WESTFARTHING_TEST_INSTALL_FAIL=23
expect_failure 23 "$script"
export WESTFARTHING_TEST_INSTALL_FAIL=0 WESTFARTHING_TEST_NO_INSTALL=1
expect_failure 127 "$script"
rm "$WESTFARTHING_TEST_CALLS"
export WESTFARTHING_TEST_QUERY_FAIL=42
expect_failure 42 "$script"
[[ ! -e $WESTFARTHING_TEST_CALLS ]]
expect_failure 2 "$script" --unknown
expect_failure 2 "$script" --check extra
printf 'Dependency setup tests passed.\n'
