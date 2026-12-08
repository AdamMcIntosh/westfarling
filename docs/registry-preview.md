# Woodpecker — Registry Preview

Open **Woodpecker — Registry Preview**, then **Open file**, or run:

```sh
westfarthing --registry -- /path/to/settings.reg
```

Woodpecker reads Windows registration-entry files without applying them. It does
not invoke `regedit`, Wine, a shell, or a Windows connection. Linux has no Windows
Registry for this tool to modify.

Expand the registry tree and select a key, then select an action/value to inspect
its type and data. **Copy path** copies only the selected key path. The source tab
shows decoded text. Key declarations, key deletions, value assignments and value
deletions remain in source order, including repeated declarations. The tree groups
paths for navigation; it does not simulate the registry's final state or assume
what already exists on another machine.

## Supported input

- `Windows Registry Editor Version 5.00` and ASCII-only `REGEDIT4` headers.
- UTF-8 with or without a BOM, or BOM-marked UTF-16LE/UTF-16BE. Older non-ASCII
  REGEDIT4 files need explicit conversion; Woodpecker does not guess a Windows
  code page.
- Full `HKEY_*` root names; abbreviated roots such as `HKCU` are rejected.
- Key declarations, `[-HKEY_...\Path]` deletions, named/default values, and
  `"Name"=-` value deletions.
- Quoted strings with escaped backslashes/quotes, DWORD hex numbers, binary
  `hex:` data, typed `hex(n):` data, and continued hexadecimal lines.
- Semicolon comment lines and supported trailing comments; blank lines and
  source line numbers are retained for inspection.

Microsoft documents the underlying
[registry value types](https://learn.microsoft.com/en-us/windows/win32/sysinfo/registry-value-types).
Woodpecker decodes common string, DWORD and QWORD types for viewing. Unknown
numeric types remain labeled with their type number and retain raw bytes.
Malformed string termination or a numeric byte-count mismatch produces a warning
and preserves the bytes; it does not invent a corrected value. Unsupported or
malformed syntax produces a line-numbered error and disables structured exports.

Validation means the file fits Woodpecker's documented parser, not that Windows
will accept every operation or that importing it is appropriate. Deleting a key
can affect descendants on a real Windows system; deletion actions are identified
in the preview and are retained in exported copies.

Limits are 4 MiB per file, 100,000 source lines, 16 KiB per physical line, 64 levels
of nesting, 4,096 characters per path, 10,000 tree nodes/sections, 20,000 values,
and 256 KiB per binary value. On-screen value previews show up to 4,096 decoded
characters or 2,048 raw bytes. The JSON report retains full parsed value data.
Very large or nonstandard files require another viewer. Loading can be cancelled.

## Export and commands

**Export .reg copy** writes the exact bytes loaded, including original encoding,
comments and deletion directives. **Export JSON** writes the parsed sections,
ordered values, types, line numbers, warnings, and summary. Both use unique names
in the chosen folder and refuse overwriting existing files. Neither edits the
source. If another program changes the source after loading, exports still use
the loaded snapshot; reopen the file to refresh it.

```sh
# Read-only validation and structured report, with no display needed:
westfarthing registry-check --json -- /path/to/settings.reg
```

The command prints JSON with `valid`, `error`, `encoding`, `sections`, `values`,
`deletions`, and `warnings`. It exits 0 for supported valid syntax, 1 for invalid
or unreadable input, and 2 for an incorrect positional argument count. Failed
parses may include partial sections for diagnostics; always check `valid`.

| Shortcut | Action |
| --- | --- |
| Ctrl+O | Open a file |
| Ctrl+1 / Ctrl+2 | Registry tree / source text |
| Ctrl+W / Ctrl+Q | Close |
| F1 / Ctrl+? | Help |

Tests cover encoding, strings and escapes, numeric/binary/multistring values,
deletions, malformed input, size bounds, cancellation, source changes after load,
exact snapshot exports, headless reports, and real QML tree selection.
