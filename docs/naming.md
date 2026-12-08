# Westfarthing tool naming

Westfarthing is the suite name. Individual tools use plain animal names followed
by a functional description. Keep the animal name unchanged in translations;
translate the description, actions, and messages. New names should be easy to
recognize, type, and distinguish within the suite.

The user approved this complete replacement of the former Tolkien tool names on
2026-12-06:

| Name | Tool |
| --- | --- |
| Owl | Keep Awake |
| Chameleon | Color Picker |
| Raven | Text Extractor |
| Meerkat | Shortcut Guide |
| Firefly | App Launcher |
| Otter | Bulk Rename |
| Pufferfish | Image Resizer |
| Beaver | File Templates |
| Falcon | File Inspector |
| Raccoon | Clipboard Tools |
| Lynx | Quick Preview |
| Fox | Command Helper |
| Bowerbird | Desktop Settings |
| Gecko | Environment Profiles |
| Badger | Hosts Editor |
| Moth | Theme Scheduler |
| Woodpecker | Registry Preview |
| Cuttlefish | Monitor Profiles |
| Squirrel | Workspaces |
| Hermit Crab | Window Layouts |
| Swift | Window Switcher |
| Porcupine | Window Pinning |
| Wren | Keyboard Manager |
| Lark | Accent Picker |
| Mantis | Screen Ruler |
| Hummingbird | Crop Preview |
| Dragonfly | Presentation Tools |
| Magpie | Command Palette (approved, planned) |
| Jerboa | Mouse Utilities (approved, planned) |
| Albatross | Cross-Computer Input (approved, deferred) |

Gecko was approved when the user accepted the Environment Profiles implementation proposal.

Bowerbird was approved for the desktop settings and configuration manager.

Fox was approved for Command Helper when the user accepted the implementation proposal.

Raccoon was subsequently approved for the Advanced Paste utility; Lynx was approved for quick file previews.

Get agreement on a shortlist before shipping a new tool name. The earlier rule
requiring Tolkien names is retired. The user also approved relaxing the earlier
no-company-name restriction for these common animal words. This is a naming
choice, not a claim that the names are commercially unique.

## Compatibility

Display names may change without changing internal identities. Existing command
flags, provider action IDs, D-Bus names, state paths, desktop filenames, and
Wayland application IDs remain stable. This preserves pinned shortcuts, installed
launcher overrides, autostart, and saved rename recovery data. Historic names in
those compatibility identifiers do not determine the displayed tool name.

Firefly remains a tray action with a hidden compatibility desktop entry. Keeping
the app drawer out of its own results avoids reopening it from itself.
