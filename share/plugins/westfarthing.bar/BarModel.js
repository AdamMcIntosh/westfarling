// Pure data and sanitization helpers for the Westfarthing Omarchy bar widget.

var MAX_TEXT_LENGTH = 240

// Neutralizes markup-shaped characters and control bytes before handing dynamic
// text to shared shell components whose internal Text format may be AutoText.
function plain(value) {
  var raw = String(value === undefined || value === null ? "" : value)
  var out = ""
  for (var i = 0; i < raw.length && out.length < MAX_TEXT_LENGTH; i++) {
    var code = raw.charCodeAt(i)
    if (code < 0x20 || code === 0x7f) {
      if (code === 0x09 || code === 0x0a || code === 0x0d) out += " "
      continue
    }
    var ch = raw.charAt(i)
    if (ch === "<") out += "\u2039"
    else if (ch === ">") out += "\u203a"
    else out += ch
  }
  return out
}

function remainingMinutes(nowMs, endsAtMs) {
  var now = Number(nowMs) || 0
  var end = Number(endsAtMs) || 0
  if (end <= 0 || end <= now) return 0
  return Math.max(1, Math.ceil((end - now) / 60000))
}

var CATEGORIES = [
  { id: "clipboard", key: "cat.clipboard" },
  { id: "files", key: "cat.files" },
  { id: "windows", key: "cat.windows" },
  { id: "input", key: "cat.input" },
  { id: "displays", key: "cat.displays" },
  { id: "system", key: "cat.system" }
]

var TOOLS = {
  clipboard: [
    { id: "color-picker", animal: "Chameleon", key: "tool.color-picker", argv: ["westfarthing", "--colors"] },
    { id: "text-extractor", animal: "Raven", key: "tool.text-extractor", argv: ["westfarthing", "--ocr"] },
    { id: "clipboard-tools", animal: "Raccoon", key: "tool.clipboard-tools", argv: ["westfarthing", "--clipboard"] },
    { id: "accent-picker", animal: "Lark", key: "tool.accent-picker", argv: ["westfarthing", "--accents"] }
  ],
  files: [
    { id: "quick-preview", animal: "Lynx", key: "tool.quick-preview", argv: ["westfarthing", "--preview"] },
    { id: "bulk-rename", animal: "Otter", key: "tool.bulk-rename", argv: ["westfarthing", "--rename"] },
    { id: "image-resizer", animal: "Pufferfish", key: "tool.image-resizer", argv: ["westfarthing", "--resize"] },
    { id: "file-templates", animal: "Beaver", key: "tool.file-templates", argv: ["westfarthing", "--templates"] },
    { id: "file-inspector", animal: "Falcon", key: "tool.file-inspector", argv: ["westfarthing", "--inspect"] },
    { id: "registry-preview", animal: "Woodpecker", key: "tool.registry-preview", argv: ["westfarthing", "--registry"] }
  ],
  windows: [
    { id: "app-launcher", animal: "Firefly", key: "tool.app-launcher", argv: ["omarchy-shell", "westfarthing.firefly", "open"] },
    { id: "workspace-profiles", animal: "Squirrel", key: "tool.workspace-profiles", argv: ["westfarthing", "--workspaces"] },
    { id: "window-layouts", animal: "Hermit Crab", key: "tool.window-layouts", argv: ["westfarthing", "--layouts"] },
    { id: "window-switcher", animal: "Swift", key: "tool.window-switcher", argv: ["westfarthing", "--switcher"] },
    { id: "window-pinning", animal: "Porcupine", key: "tool.window-pinning", argv: ["westfarthing", "--pinning"] }
  ],
  input: [
    { id: "command-palette", animal: "Magpie", key: "tool.command-palette", argv: ["westfarthing", "--palette"] },
    { id: "shortcut-guide", animal: "Meerkat", key: "tool.shortcut-guide", argv: ["westfarthing", "--shortcuts"] },
    { id: "mouse-utilities", animal: "Jerboa", key: "tool.mouse-utilities", argv: ["westfarthing", "--mouse"] },
    { id: "cross-computer-input", animal: "Albatross", key: "tool.cross-computer-input", argv: ["westfarthing", "--input-share"] },
    { id: "keyboard-manager", animal: "Wren", key: "tool.keyboard-manager", argv: ["westfarthing", "--keyboard"] }
  ],
  displays: [
    { id: "presentation-tools", animal: "Dragonfly", key: "tool.presentation-tools", argv: ["westfarthing", "--present"] },
    { id: "crop-preview", animal: "Hummingbird", key: "tool.crop-preview", argv: ["westfarthing", "--crop"] },
    { id: "screen-ruler", animal: "Mantis", key: "tool.screen-ruler", argv: ["westfarthing", "--ruler"] },
    { id: "monitor-profiles", animal: "Cuttlefish", key: "tool.monitor-profiles", argv: ["westfarthing", "--monitors"] },
    { id: "theme-scheduler", animal: "Moth", key: "tool.theme-scheduler", argv: ["westfarthing", "--theme-scheduler"] }
  ],
  system: [
    { id: "awake", animal: "Owl", key: "tool.awake", argv: ["westfarthing", "--window"] },
    { id: "desktop-settings", animal: "Bowerbird", key: "tool.desktop-settings", argv: ["westfarthing", "--settings"] },
    { id: "environment-profiles", animal: "Gecko", key: "tool.environment-profiles", argv: ["westfarthing", "--environment"] },
    { id: "hosts-editor", animal: "Badger", key: "tool.hosts-editor", argv: ["westfarthing", "--hosts"] }
  ]
}

function categories() {
  return CATEGORIES
}

function toolsForCategory(catId) {
  var list = TOOLS[String(catId || "")]
  return Array.isArray(list) ? list : TOOLS.clipboard
}

if (typeof module !== "undefined") {
  module.exports = {
    plain: plain,
    remainingMinutes: remainingMinutes,
    categories: categories,
    toolsForCategory: toolsForCategory
  }
}
