#!/bin/bash
# Isolated command and shell fixtures: no real package operations or startup edits.
set -euo pipefail
binary=$(realpath "$1")
hook=$(realpath "$2")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/bin"
export FOX_TEST_CALLS="$work/calls" FOX_TEST_MODE=success
cat > "$work/bin/pacman" <<'FAKE'
#!/bin/bash
printf '%s\n' "$@" > "$FOX_TEST_CALLS"
case "$FOX_TEST_MODE" in
success)
    printf 'extra\0fox-package\0v1\0usr/bin/git\n'
    printf 'extra\0fox-package\0v1\0usr/bin/git\n'
    printf 'extra\0irrelevant\0v1\0usr/share/git\n'
    ;;
empty) exit 1 ;;
warning) printf "warning: database file does not exist\n" >&2 ;;
failure) exit 2 ;;
timeout) exec /usr/bin/sleep 30 ;;
oversized) exec /usr/bin/head -c 1100000 /dev/zero ;;
esac
FAKE
printf '#!/bin/bash\nexit 99\n' > "$work/bin/git"
printf '#!/bin/bash\nexit 99\n' > "$work/bin/gate"
chmod +x "$work/bin/"*
run() {
    local expected=$1; shift
    local result=0
    env PATH="$work/bin" DISPLAY= WAYLAND_DISPLAY= "$binary" command-not-found "$@" > "$work/out" 2> "$work/err" || result=$?
    if [[ $result != "$expected" ]]; then cat "$work/out" "$work/err"; echo "Expected $expected; got $result" >&2; exit 1; fi
}
run 0 --json -- git
grep -q '"installed": true' "$work/out"
[[ $(grep -c '"package": "fox-package"' "$work/out") == 1 ]]
! grep -q irrelevant "$work/out"
printf '%s\n' -F --machinereadable -- usr/bin/git usr/sbin/git > "$work/expected"
cmp "$work/expected" "$work/calls"
export FOX_TEST_MODE=empty
run 0 --json -- gti
grep -q '"git"' "$work/out"
grep -q '"packageStatus": "ok"' "$work/out"
run 0 --json -- gite
grep -q '"git"' "$work/out"
run 0 -- zzzzzzzzzzzz
grep -q 'No matching package' "$work/out"
for input in '../git' 'git status' $'git\n' '$(touch pwned)' '-Fy' $'git\033[31m'; do
    rm -f "$work/calls"
    run 2 --json -- "$input"
    [[ ! -e "$work/calls" ]]
done
run 2 -- git extra
export FOX_TEST_MODE=warning
run 1 --json -- git
grep -q '"packageStatus": "incomplete"' "$work/out"
grep -q 'sudo pacman -Fy' "$work/err"
export FOX_TEST_MODE=failure
run 1 --json -- git
grep -q '"packageStatus": "error"' "$work/out"
export FOX_TEST_MODE=timeout
run 1 --json -- git
grep -q 'timed out' "$work/err"
export FOX_TEST_MODE=oversized
run 1 --json -- git
grep -q 'output limit' "$work/err"
rm "$work/bin/pacman"
run 1 --json -- gti
grep -q '"packageStatus": "unavailable"' "$work/out"
grep -q '"git"' "$work/out"

# Bash never intercepts scripts, replaces a handler, forwards arguments, or changes 127.
export FOX_TEST_HOOK="$hook"
/bin/bash --noprofile --norc -c 'source "$FOX_TEST_HOOK"; ! declare -F command_not_found_handle'
/bin/bash --noprofile --norc -ic 'command_not_found_handle() { return 42; }; source "$FOX_TEST_HOOK"; command_not_found_handle; test "$?" = 42' > "$work/shell" 2>&1
cat > "$work/bin/westfarthing" <<'FAKE'
#!/bin/bash
printf '%s\n' "$@" > "$FOX_TEST_CALLS"
printf 'Fox test output\n'
exit 1
FAKE
chmod +x "$work/bin/westfarthing"
env PATH="$work/bin" /bin/bash --noprofile --norc -ic 'source "$FOX_TEST_HOOK"; source "$FOX_TEST_HOOK"; doesnotexist private-argument; test "$?" = 127' > "$work/shellout" 2> "$work/shellerr"
printf '%s\n' command-not-found -- doesnotexist > "$work/expected"
cmp "$work/expected" "$work/calls"
[[ ! -s "$work/shellout" ]]
grep -q 'Fox test output' "$work/shellerr"
rm "$work/bin/westfarthing"
env PATH="$work/bin" /bin/bash --noprofile --norc -ic 'source "$FOX_TEST_HOOK"; doesnotexist; test "$?" = 127' > "$work/shellout" 2> "$work/shellerr"
grep -q 'command not found' "$work/shellerr"
echo 'Fox lookup and Bash integration tests passed.'
