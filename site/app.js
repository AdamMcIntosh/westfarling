(() => {
const DOCS_BASE = "https://github.com/AdamMcIntosh/westfarthing/blob/master/docs/";

const INSTALL_TABS = [
  {
    id: "marketplace",
    label: "Omarchy Plugin + Guided Suite",
    code: "omarchy plugin add https://github.com/AdamMcIntosh/westfarthing-bar --enable",
    caption:
      "Adds Owl keep-awake to your Omarchy bar immediately; open the popup and click “Install Westfarthing (30 tools)” to install the full C++ / Qt 6 suite."
  },
  {
    id: "package",
    label: "Omarchy Package (omarchy-pkgs)",
    code: "omarchy-pkg-add westfarthing\nomarchy bar put westfarthing.bar --section right",
    caption:
      "Installs all 30 utilities, bespoke SVG launcher icons, Fox shell hook, Strata actions, and both Quickshell plugins (submitted in omacom/omarchy-pkgs PR #4986)."
  },
  {
    id: "source",
    label: "Build from Source (~/.local)",
    code: "git clone https://github.com/AdamMcIntosh/westfarthing.git\ncd westfarthing\nbin/setup-dependencies\nbin/build && bin/test\ncmake --install build --prefix ~/.local",
    caption:
      "Compiles the single C++17 / Qt 6 binary, runs the offscreen test suite, and installs launchers and icons into ~/.local (run ~/.local/share/westfarthing/setup-desktop afterward if you also want the opt-in Firefly dock drawer)."
  }
];

const SHOWCASE_SLIDES = [
  {
    id: "bar",
    label: "Bar Widget & Desktop",
    src: "assets/screenshots/bar-widget.png",
    alt: "Westfarthing native Omarchy bar widget open beside Magpie and Chameleon on Hyprland",
    caption:
      "westfarthing.bar anchored on the Omarchy bar with an active 30m Owl timer, 6-category launcher grid, and Magpie command palette."
  },
  {
    id: "palette",
    label: "Magpie Palette",
    src: "assets/screenshots/toolbox.png",
    alt: "Magpie command palette searching Westfarthing tools with starred favorites",
    caption:
      "Magpie searches all 30 utilities, desktop actions, = math expressions, and #HEX colors with pinned favorites and live session readiness badges."
  },
  {
    id: "bowerbird",
    label: "Bowerbird Studio",
    src: "assets/screenshots/desktop-settings.png",
    alt: "Bowerbird desktop settings editing the Tokyo Night palette with live preview",
    caption:
      "Bowerbird edits Omarchy themes, Hyprland geometry, default apps, launcher visibility, and saved profiles—and preserves your pinned apps, defaults, and Super+Shift+F shortcut across Omarchy updates."
  },
  {
    id: "chameleon",
    label: "Chameleon Colors",
    src: "assets/screenshots/colors.png",
    alt: "Chameleon color picker inspecting #7AA2F7 with history and Tokyo Night named palette",
    caption:
      "Chameleon samples screen pixels via hyprpicker, formats HEX/RGB/HSL values, tracks recent swatches, and organizes named color palettes."
  },
  {
    id: "raccoon",
    label: "Raccoon Clipboard",
    src: "assets/screenshots/clipboard.png",
    alt: "Raccoon clipboard tools formatting compact JSON into indented JSON",
    caption:
      "Raccoon previews 100% local clipboard conversions—pretty/compact JSON, JSON strings, HTML ↔ Markdown, and plain-text stripping—before copying."
  },
  {
    id: "otter",
    label: "Otter Bulk Rename",
    src: "assets/screenshots/rename.png",
    alt: "Otter bulk rename previewing multi-file diff rows before applying",
    caption:
      "Otter previews find/replace and regular-expression batch renames with collision checks and an immutable inode-tracked undo journal."
  },
  {
    id: "pufferfish",
    label: "Pufferfish Resizer",
    src: "assets/screenshots/resize.png",
    alt: "Pufferfish image resizer previewing 1280x720 output copies with thumbnails",
    caption:
      "Pufferfish batch-resizes image copies with fit-inside or center-crop previews, preserving originals untouched."
  }
];

const CATEGORIES = [
  { id: "all", label: "All Utilities" },
  { id: "clipboard", label: "Clipboard & Text" },
  { id: "files", label: "Files" },
  { id: "windows", label: "Windows" },
  { id: "input", label: "Input" },
  { id: "displays", label: "Displays" },
  { id: "system", label: "System & Settings" }
];

const TOOLS = [
  {
    animal: "Magpie",
    role: "Command Palette",
    category: "input",
    icon: "westfarthing-magpie.svg",
    flag: "westfarthing --palette",
    doc: "command-palette.md",
    desc: "Spotlight-style launcher searching all 30 utilities, Omarchy actions, inline = math expressions, and #HEX color lookups."
  },
  {
    animal: "Owl",
    role: "Keep Awake",
    category: "system",
    icon: "westfarthing-dunhere.svg",
    flag: "westfarthing.bar / --window",
    doc: "keep-awake.md",
    desc: "Holds the desktop awake for 30m, 1h, 2h, or ∞ via scoped D-Bus ScreenSaver inhibition with zero idle timers or processes."
  },
  {
    animal: "Bowerbird",
    role: "Desktop Settings",
    category: "system",
    icon: "westfarthing-bowerbird.svg",
    flag: "westfarthing --settings",
    doc: "desktop-settings.md",
    desc: "Configures Omarchy themes, HEX palettes, Hyprland geometry, default apps, launcher visibility, and saved profiles—and preserves pinned packages, defaults, and shortcuts across Omarchy OS updates."
  },
  {
    animal: "Chameleon",
    role: "Color Picker",
    category: "clipboard",
    icon: "westfarthing-niphredil.svg",
    flag: "westfarthing --colors",
    doc: "color-picker.md",
    desc: "Picks screen pixels with hyprpicker, copies HEX, RGB, or HSL, maintains a 100-color history, and saves named palettes."
  },
  {
    animal: "Raven",
    role: "Text Extractor (OCR)",
    category: "clipboard",
    icon: "westfarthing-angerthas.svg",
    flag: "westfarthing --ocr",
    doc: "text-extractor.md",
    desc: "Extracts text from portal screenshots or local images into an editable buffer using Tesseract OCR with language readiness checks."
  },
  {
    animal: "Raccoon",
    role: "Clipboard Tools",
    category: "clipboard",
    icon: "westfarthing-raccoon.svg",
    flag: "westfarthing --clipboard",
    doc: "clipboard-tools.md",
    desc: "Previews local clipboard transforms—JSON pretty/compact/escape, HTML ↔ Markdown, and plain text—before writing back to Wayland clipboard."
  },
  {
    animal: "Lark",
    role: "Accent Picker",
    category: "clipboard",
    icon: "westfarthing-lark.svg",
    flag: "westfarthing --accents",
    doc: "accent-picker.md",
    desc: "Finds accented Latin characters, diacritics, and symbols with instant UTF-8 copy and XCompose keystroke hints."
  },
  {
    animal: "Lynx",
    role: "Quick Preview",
    category: "files",
    icon: "westfarthing-lynx.svg",
    flag: "westfarthing --preview",
    doc: "quick-preview.md",
    desc: "Spacebar-style instant file previews via Sushi with selection keyboard navigation and Strata or Folio file-manager handoff."
  },
  {
    animal: "Otter",
    role: "Bulk Rename",
    category: "files",
    icon: "westfarthing-dirhaval.svg",
    flag: "westfarthing --rename",
    doc: "bulk-rename.md",
    desc: "Previews substring and regex batch renames across files, prevents overwrites, and records an inode-verified undo journal."
  },
  {
    animal: "Pufferfish",
    role: "Image Resizer",
    category: "files",
    icon: "westfarthing-hirilorn.svg",
    flag: "westfarthing --resize",
    doc: "image-resizer.md",
    desc: "Batch-resizes PNG and JPEG copies with fit-inside or center-crop thumbnail previews without touching original files."
  },
  {
    animal: "Beaver",
    role: "File Templates",
    category: "files",
    icon: "westfarthing-enerdhil.svg",
    flag: "westfarthing --templates",
    doc: "file-templates.md",
    desc: "Scaffolds new files and project folder structures from reusable variables and templates with atomic creation previews."
  },
  {
    animal: "Falcon",
    role: "File Inspector",
    category: "files",
    icon: "westfarthing-mablung.svg",
    flag: "westfarthing --inspect",
    doc: "file-inspector.md",
    desc: "Read-only /proc inspector revealing which running processes hold open descriptors, locks, or working directories on a path."
  },
  {
    animal: "Woodpecker",
    role: "Registry Preview",
    category: "files",
    icon: "westfarthing-woodpecker.svg",
    flag: "westfarthing --registry",
    doc: "registry-preview.md",
    desc: "Safely parses UTF-8 and UTF-16 Windows .reg files into a searchable key/value tree with validation and JSON snapshot export."
  },
  {
    animal: "Firefly",
    role: "App Launcher",
    category: "windows",
    icon: "westfarthing-ost-in-edhil.svg",
    flag: "westfarthing.firefly open",
    doc: "bar-widget.md",
    desc: "Opens Omarchy’s full application grid from the dock or bar while clearing launch OSD feedback cleanly via Quickshell IPC."
  },
  {
    animal: "Squirrel",
    role: "Workspaces",
    category: "windows",
    icon: "westfarthing-squirrel.svg",
    flag: "westfarthing --workspaces",
    doc: "workspace-profiles.md",
    desc: "Captures named multi-app workspace arrangements, reuses existing running windows, and previews Hyprland placement before launch."
  },
  {
    animal: "Hermit Crab",
    role: "Window Layouts",
    category: "windows",
    icon: "westfarthing-hermit-crab.svg",
    flag: "westfarthing --layouts",
    doc: "window-layouts.md",
    desc: "Designs custom percentage-based floating window zones per monitor with reviewed window placement and session restore."
  },
  {
    animal: "Swift",
    role: "Window Switcher",
    category: "windows",
    icon: "westfarthing-swift.svg",
    flag: "westfarthing --switcher",
    doc: "window-switcher.md",
    desc: "Cycles rapidly across windows belonging to the same application class across all Hyprland workspaces."
  },
  {
    animal: "Porcupine",
    role: "Window Pinning",
    category: "windows",
    icon: "westfarthing-porcupine.svg",
    flag: "westfarthing --pinning",
    doc: "window-pinning.md",
    desc: "Reviews and toggles always-on-top / pinned floating window states on Hyprland with one-click previous-geometry restore."
  },
  {
    animal: "Albatross",
    role: "Cross-Computer Input",
    category: "input",
    icon: "westfarthing-albatross.svg",
    flag: "westfarthing --input-share",
    doc: "cross-computer-input.md",
    desc: "Shares mouse and keyboard across LAN machines over DTLS-encrypted lan-mouse with pinned SHA-256 certificate fingerprints."
  },
  {
    animal: "Meerkat",
    role: "Shortcut Guide",
    category: "input",
    icon: "westfarthing-pengolodh.svg",
    flag: "westfarthing --shortcuts",
    doc: "shortcut-guide.md",
    desc: "Inspects live Hyprland keybindings, mouse drag bindings, zoom shortcuts, and Westfarthing per-window shortcut manifests."
  },
  {
    animal: "Jerboa",
    role: "Mouse Utilities",
    category: "input",
    icon: "westfarthing-jerboa.svg",
    flag: "westfarthing --mouse",
    doc: "mouse-utilities.md",
    desc: "Jumps and locates the cursor across multi-monitor setups and manages Hyprland cursor visibility and warping policies."
  },
  {
    animal: "Wren",
    role: "Keyboard Manager",
    category: "input",
    icon: "westfarthing-wren.svg",
    flag: "westfarthing --keyboard",
    doc: "keyboard-manager.md",
    desc: "Saves, previews, and tests XKB / Hyprland keyboard layout and variant profiles with an automatic timed safety revert."
  },
  {
    animal: "Dragonfly",
    role: "Presentation Tools",
    category: "displays",
    icon: "westfarthing-dragonfly.svg",
    flag: "westfarthing --present",
    doc: "presentation-tools.md",
    desc: "Draws vector ink annotations, highlights, and pan/zoom magnifiers over frozen slides or PipeWire ScreenCast shares."
  },
  {
    animal: "Hummingbird",
    role: "Crop Preview",
    category: "displays",
    icon: "westfarthing-hummingbird.svg",
    flag: "westfarthing --crop",
    doc: "crop-preview.md",
    desc: "Crops a clean floating picture-in-picture window from a frozen capture or live PipeWire ScreenCast without forwarding clicks."
  },
  {
    animal: "Mantis",
    role: "Screen Ruler",
    category: "displays",
    icon: "westfarthing-mantis.svg",
    flag: "westfarthing --ruler",
    doc: "screen-ruler.md",
    desc: "Measures exact source-pixel coordinates, width, height, and diagonal distances across screenshots with pixel-grid zoom."
  },
  {
    animal: "Cuttlefish",
    role: "Monitor Profiles",
    category: "displays",
    icon: "westfarthing-cuttlefish.svg",
    flag: "westfarthing --monitors",
    doc: "monitor-profiles.md",
    desc: "Adjusts supported DDC/CI hardware brightness, contrast, and speaker volume and applies saved multi-display profiles."
  },
  {
    animal: "Moth",
    role: "Theme Scheduler",
    category: "displays",
    icon: "westfarthing-moth.svg",
    flag: "westfarthing --theme-scheduler",
    doc: "theme-scheduler.md",
    desc: "Automates day/night Omarchy theme transitions via a native user systemd timer with one-click temporary pause."
  },
  {
    animal: "Gecko",
    role: "Environment Profiles",
    category: "system",
    icon: "westfarthing-gecko.svg",
    flag: "westfarthing --environment",
    doc: "environment-profiles.md",
    desc: "Manages named sets of environment variables and launches isolated apps or terminals without polluting shell dotfiles."
  },
  {
    animal: "Badger",
    role: "Hosts Editor",
    category: "system",
    icon: "westfarthing-badger.svg",
    flag: "westfarthing --hosts",
    doc: "hosts-editor.md",
    desc: "Edits /etc/hosts entries with syntax validation, diff review, Polkit-authenticated saves, and timestamped rollback backups."
  },
  {
    animal: "Fox",
    role: "Command Helper",
    category: "system",
    icon: "westfarthing.svg",
    flag: "source fox.bash",
    doc: "command-helper.md",
    desc: "Opt-in interactive Bash command-not-found assistant suggesting close local executables and matching Arch packages."
  }
];

function initTheme() {
  const select = document.getElementById("theme-select");
  let saved = "tokyo-night";
  try {
    saved = localStorage.getItem("wf-site-theme") || "tokyo-night";
  } catch (_) {}
  document.documentElement.dataset.theme = saved;
  if (select) {
    select.value = saved;
    select.addEventListener("change", () => {
      const next = select.value;
      document.documentElement.dataset.theme = next;
      try {
        localStorage.setItem("wf-site-theme", next);
      } catch (_) {}
    });
  }
}

function initInstallSwitcher() {
  const tabsEl = document.getElementById("install-tabs");
  const codeEl = document.getElementById("install-code");
  const captionEl = document.getElementById("install-caption");
  const copyBtn = document.getElementById("copy-install-btn");
  let current = INSTALL_TABS[0];

  function selectTab(tab) {
    current = tab;
    codeEl.textContent = tab.code;
    captionEl.textContent = tab.caption;
    for (const btn of tabsEl.querySelectorAll(".install-tab")) {
      const active = btn.dataset.tab === tab.id;
      btn.classList.toggle("active", active);
      btn.setAttribute("aria-selected", String(active));
    }
  }

  for (const tab of INSTALL_TABS) {
    const btn = document.createElement("button");
    btn.type = "button";
    btn.className = "install-tab";
    btn.dataset.tab = tab.id;
    btn.setAttribute("role", "tab");
    btn.textContent = tab.label;
    btn.addEventListener("click", () => selectTab(tab));
    tabsEl.appendChild(btn);
  }

  copyBtn.addEventListener("click", async () => {
    try {
      await navigator.clipboard.writeText(current.code);
      copyBtn.textContent = "Copied!";
      setTimeout(() => {
        copyBtn.textContent = "Copy";
      }, 1600);
    } catch (_) {
      copyBtn.textContent = "Select & copy";
    }
  });

  selectTab(INSTALL_TABS[0]);
}

function initShowcase() {
  const tabsEl = document.getElementById("showcase-tabs");
  const imgEl = document.getElementById("showcase-img");
  const captionEl = document.getElementById("showcase-caption");
  const stageEl = document.getElementById("showcase-stage");
  const lightbox = document.getElementById("lightbox");
  const lightboxImg = document.getElementById("lightbox-img");
  const lightboxClose = document.getElementById("lightbox-close");
  let current = SHOWCASE_SLIDES[0];

  function selectSlide(slide) {
    current = slide;
    imgEl.src = slide.src;
    imgEl.alt = slide.alt;
    captionEl.textContent = slide.caption;
    for (const btn of tabsEl.querySelectorAll(".showcase-tab")) {
      const active = btn.dataset.slide === slide.id;
      btn.classList.toggle("active", active);
      btn.setAttribute("aria-selected", String(active));
    }
  }

  for (const slide of SHOWCASE_SLIDES) {
    const btn = document.createElement("button");
    btn.type = "button";
    btn.className = "showcase-tab";
    btn.dataset.slide = slide.id;
    btn.setAttribute("role", "tab");
    btn.textContent = slide.label;
    btn.addEventListener("click", () => selectSlide(slide));
    tabsEl.appendChild(btn);
  }

  function closeLightbox() {
    lightbox.hidden = true;
  }

  stageEl.addEventListener("click", () => {
    lightboxImg.src = current.src;
    lightboxImg.alt = current.alt;
    lightbox.hidden = false;
  });
  lightboxClose.addEventListener("click", closeLightbox);
  lightbox.addEventListener("click", (e) => {
    if (e.target === lightbox) closeLightbox();
  });
  document.addEventListener("keydown", (e) => {
    if (e.key === "Escape" && !lightbox.hidden) closeLightbox();
  });

  selectSlide(SHOWCASE_SLIDES[0]);
}

function initExplorer() {
  const pillsEl = document.getElementById("category-pills");
  const gridEl = document.getElementById("tools-grid");
  const searchInput = document.getElementById("tool-search");
  let activeCategory = "all";
  let query = "";

  function countForCategory(catId) {
    if (catId === "all") return TOOLS.length;
    return TOOLS.filter((t) => t.category === catId).length;
  }

  function renderPills() {
    pillsEl.textContent = "";
    for (const cat of CATEGORIES) {
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "cat-pill" + (cat.id === activeCategory ? " active" : "");
      btn.textContent = `${cat.label} (${countForCategory(cat.id)})`;
      btn.addEventListener("click", () => {
        activeCategory = cat.id;
        renderPills();
        renderTools();
      });
      pillsEl.appendChild(btn);
    }
  }

  function renderTools() {
    const q = query.trim().toLowerCase();
    const filtered = TOOLS.filter((t) => {
      if (activeCategory !== "all" && t.category !== activeCategory) return false;
      if (!q) return true;
      return (
        t.animal.toLowerCase().includes(q) ||
        t.role.toLowerCase().includes(q) ||
        t.desc.toLowerCase().includes(q) ||
        t.flag.toLowerCase().includes(q)
      );
    });

    gridEl.textContent = "";
    if (filtered.length === 0) {
      const empty = document.createElement("div");
      empty.className = "empty-results";
      empty.textContent = `No utilities matched “${query}”. Try searching by animal name, function, or CLI flag.`;
      gridEl.appendChild(empty);
      return;
    }

    for (const tool of filtered) {
      const card = document.createElement("article");
      card.className = "tool-card";

      const topBlock = document.createElement("div");
      const top = document.createElement("div");
      top.className = "tool-top";

      const img = document.createElement("img");
      img.className = "tool-icon";
      img.src = `assets/icons/${tool.icon}`;
      img.alt = `${tool.animal} icon`;
      img.loading = "lazy";

      const titles = document.createElement("div");
      titles.className = "tool-titles";
      const h3 = document.createElement("h3");
      h3.textContent = tool.animal;
      const role = document.createElement("div");
      role.className = "tool-role";
      role.textContent = tool.role;
      titles.append(h3, role);
      top.append(img, titles);

      const desc = document.createElement("p");
      desc.className = "tool-desc";
      desc.textContent = tool.desc;
      topBlock.append(top, desc);

      const footer = document.createElement("div");
      footer.className = "tool-footer";
      const flag = document.createElement("code");
      flag.className = "tool-flag";
      flag.textContent = tool.flag;

      const link = document.createElement("a");
      link.href = DOCS_BASE + tool.doc;
      link.target = "_blank";
      link.rel = "noreferrer";
      link.textContent = "Guide ↗";
      footer.append(flag, link);

      card.append(topBlock, footer);
      gridEl.appendChild(card);
    }
  }

  searchInput.addEventListener("input", () => {
    query = searchInput.value;
    renderTools();
  });

  document.addEventListener("keydown", (e) => {
    if (e.key === "/" && document.activeElement !== searchInput) {
      const tag = document.activeElement?.tagName;
      if (tag !== "INPUT" && tag !== "TEXTAREA" && tag !== "SELECT") {
        e.preventDefault();
        searchInput.focus();
      }
    }
  });

  renderPills();
  renderTools();
}

initTheme();
initInstallSwitcher();
initShowcase();
initExplorer();
})();
