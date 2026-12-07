# Fox is opt-in and interactive only. Never replace another provider's handler.
if [[ $- == *i* ]] && ! declare -F command_not_found_handle >/dev/null; then
    command_not_found_handle() {
        # Pass only the missing command's name: arguments may contain private data.
        if command -v westfarthing >/dev/null 2>&1; then
            command westfarthing command-not-found -- "$1" >&2
        else
            printf 'bash: %s: command not found\n' "$1" >&2
        fi
        return 127
    }
fi
