# Raccoon — Clipboard Tools

![Raccoon JSON conversion preview](clipboard.png)

Open **Raccoon** from the launcher or Westfarthing tray, or run
`westfarthing --clipboard`. Choose a conversion, type text or select **Read
clipboard**, then **Preview**. **Copy result** explicitly replaces the clipboard
with the preview as plain text. Switch to your destination app and paste normally.
Nothing reads the clipboard when the window opens. Clipboard access uses
`wl-paste` and `wl-copy` from the optional `wl-clipboard` package; typing and
previewing work without them. Failed reads retain your draft.

| Conversion | Behavior |
| --- | --- |
| Plain text | Keeps the text unchanged, removing clipboard rich-text formats when copied. |
| Format / Compact JSON | Validates one JSON value using Qt, then adjusts whitespace while preserving number tokens, key order, duplicates, and string escapes. Qt's nesting and numeric-range limits apply. |
| Text to JSON string | Quotes and escapes arbitrary text as one JSON string. |
| HTML to plain text / Markdown | Reads clipboard HTML, or converts HTML source typed into the editor. |
| Markdown to plain text / HTML | Converts the supported GitHub-flavored Markdown subset. HTML output is source text, not a rendered page or rich-text clipboard payload. |

Input is limited to 256 KiB of UTF-8 and output to 1 MiB. Invalid JSON, invalid
clipboard UTF-8, unavailable formats/providers, and timeouts produce visible
errors. Conversions run on a worker thread; cancellation discards the pending
result. Clipboard requests time out after ten seconds. Cancelling a copy cannot
undo a write the clipboard provider has already completed.

HTML and Markdown conversion uses Qt's supported subset, so complex layouts,
styles, and unsupported markup may be lost. The conversion document refuses
external resources, and previews display plain source text. This is a format
converter, **not an HTML sanitizer**: inspect generated HTML before using it on a
website. JSON formatting does not infer schemas or convert XML/CSV to JSON.

Drafts stay in memory, are cleared when the window closes, and are never logged
or saved by Raccoon. Closing, clearing, or replacing an uncopied draft asks for
confirmation. Edits or conversion changes invalidate the previous preview, so
an old result cannot be copied accidentally. The desktop's own clipboard
manager may retain text you copy. No history, AI, media conversion, simulated
keystrokes, or automatic target-app paste is included in this first slice.

| Shortcut | Action |
| --- | --- |
| Ctrl+R | Read clipboard (confirm replacing an uncopied draft) |
| Ctrl+Enter | Preview conversion |
| Ctrl+Shift+C | Copy the current result |
| Ctrl+W / Ctrl+Q | Close this tool |
| F1 | Help |

## Command line

Convert UTF-8 standard input without touching the system clipboard or requiring
a display:

```sh
printf '%s' '{"title":"Example","enabled":true}' | westfarthing transform --mode json-format
printf '%s' '<b>Hello</b>' | westfarthing transform --mode html-markdown --json
```

Modes: `plain-text`, `json-format`, `json-compact`, `json-string`, `html-text`,
`html-markdown`, `markdown-text`, `markdown-html`. `--json` returns a JSON object
with `valid`, `error`, and `result`; otherwise stdout contains the exact result
without an extra newline. Errors go to stderr and return exit status 1. No
content is passed through a shell command by the application.
