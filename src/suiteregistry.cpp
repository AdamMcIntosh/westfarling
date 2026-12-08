#include "suiteregistry.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

SuiteEnvironment SuiteEnvironment::live() {
  SuiteEnvironment env;
  env.findExecutable = [](const QString &program) {
    if (program == "westfarthing") {
      const QString sibling =
          QCoreApplication::applicationDirPath() + "/westfarthing";
      if (QFileInfo(sibling).isExecutable())
        return sibling;
    }
    if (program == "westfarthing-hosts-save") {
      const QString local = QDir(QCoreApplication::applicationDirPath())
                                .absoluteFilePath("../libexec/westfarthing-hosts-save");
      if (QFileInfo(local).isExecutable())
        return local;
      const QString build =
          QCoreApplication::applicationDirPath() + "/westfarthing-hosts-save";
      if (QFileInfo(build).isExecutable())
        return build;
      if (QFileInfo("/usr/libexec/westfarthing-hosts-save").isExecutable())
        return QStringLiteral("/usr/libexec/westfarthing-hosts-save");
    }
    return QStandardPaths::findExecutable(program);
  };
  env.pathExists = [](const QString &path) { return QFileInfo::exists(path); };
  env.envVar = [](const QString &name) { return qEnvironmentVariable(name.toUtf8().constData()); };
  env.ocrLanguages = []() {
    QStringList langs;
    const QString tess = QStandardPaths::findExecutable("tesseract");
    if (!tess.isEmpty()) {
      QProcess proc;
      proc.start(tess, {"--list-langs"});
      if (proc.waitForFinished(2500) && proc.exitCode() == 0) {
        const auto lines =
            QString::fromUtf8(proc.readAllStandardOutput()).split('\n', Qt::SkipEmptyParts);
        for (int i = 0; i < lines.size(); ++i) {
          const QString trimmed = lines[i].trimmed();
          if (i == 0 && trimmed.startsWith("List of available languages"))
            continue;
          if (!trimmed.isEmpty() && trimmed != "osd")
            langs.append(trimmed);
        }
      }
    }
    return langs;
  };
  const auto bus = QDBusConnection::sessionBus();
  env.sessionBusConnected = bus.isConnected();
  if (env.sessionBusConnected && bus.interface()) {
    env.desktopPortalAvailable =
        bus.interface()->isServiceRegistered("org.freedesktop.portal.Desktop").value();
  }
  return env;
}

SuiteRegistry::SuiteRegistry(QObject *parent) : QObject(parent) {}

QString SuiteRegistry::categoryTitle(const QString &categoryId) {
  if (categoryId == "clipboard-text")
    return tr("Clipboard & Text");
  if (categoryId == "files")
    return tr("Files");
  if (categoryId == "windows")
    return tr("Windows");
  if (categoryId == "input")
    return tr("Input");
  if (categoryId == "displays")
    return tr("Displays");
  if (categoryId == "system-settings")
    return tr("System & Settings");
  return tr("Tools");
}

QString SuiteRegistry::toolTitle(const QString &id) {
  if (id == "awake")
    return tr("Owl — Keep Awake");
  if (id == "color-picker")
    return tr("Chameleon — Color Picker");
  if (id == "text-extractor")
    return tr("Raven — Text Extractor");
  if (id == "clipboard-tools")
    return tr("Raccoon — Clipboard Tools");
  if (id == "accent-picker")
    return tr("Lark — Accent Picker");
  if (id == "quick-preview")
    return tr("Lynx — Quick Preview");
  if (id == "bulk-rename")
    return tr("Otter — Bulk Rename");
  if (id == "image-resizer")
    return tr("Pufferfish — Image Resizer");
  if (id == "file-templates")
    return tr("Beaver — File Templates");
  if (id == "file-inspector")
    return tr("Falcon — File Inspector");
  if (id == "registry-preview")
    return tr("Woodpecker — Registry Preview");
  if (id == "app-launcher")
    return tr("Firefly — App Launcher");
  if (id == "workspace-profiles")
    return tr("Squirrel — Workspaces");
  if (id == "window-layouts")
    return tr("Hermit Crab — Window Layouts");
  if (id == "window-switcher")
    return tr("Swift — Window Switcher");
  if (id == "window-pinning")
    return tr("Porcupine — Window Pinning");
  if (id == "shortcut-guide")
    return tr("Meerkat — Shortcut Guide");
  if (id == "command-palette")
    return tr("Magpie — Command Palette");
  if (id == "mouse-utilities")
    return tr("Jerboa — Mouse Utilities");
  if (id == "cross-computer-input")
    return tr("Albatross — Cross-Computer Input");
  if (id == "keyboard-manager")
    return tr("Wren — Keyboard Manager");
  if (id == "command-helper")
    return tr("Fox — Command Helper");
  if (id == "presentation-tools")
    return tr("Dragonfly — Presentation Tools");
  if (id == "crop-preview")
    return tr("Hummingbird — Crop Preview");
  if (id == "screen-ruler")
    return tr("Mantis — Screen Ruler");
  if (id == "monitor-profiles")
    return tr("Cuttlefish — Monitor Profiles");
  if (id == "theme-scheduler")
    return tr("Moth — Theme Scheduler");
  if (id == "desktop-settings")
    return tr("Bowerbird — Desktop Settings");
  if (id == "environment-profiles")
    return tr("Gecko — Environment Profiles");
  if (id == "hosts-editor")
    return tr("Badger — Hosts Editor");
  return id;
}

QString SuiteRegistry::toolSummary(const QString &id) {
  if (id == "awake")
    return tr("Pauses automatic desktop idle lock for a chosen duration");
  if (id == "color-picker")
    return tr("Picks screen colors, copies HEX/RGB/HSL, and manages palettes");
  if (id == "text-extractor")
    return tr("Extracts text from a selected screen region with Tesseract OCR");
  if (id == "clipboard-tools")
    return tr("Previews local clipboard text conversions and copies results");
  if (id == "accent-picker")
    return tr("Searches accented characters, copies UTF-8, and shows Compose hints");
  if (id == "quick-preview")
    return tr("Previews local files with Sushi and browses selections with Strata or Folio");
  if (id == "bulk-rename")
    return tr("Previews and applies bulk file renames with recoverable undo");
  if (id == "image-resizer")
    return tr("Resizes image copies with fit or center-crop previews");
  if (id == "file-templates")
    return tr("Creates new files and folders from starter or custom templates");
  if (id == "file-inspector")
    return tr("Lists local processes referencing a file or folder");
  if (id == "registry-preview")
    return tr("Inspects Windows .reg files read-only and exports snapshots");
  if (id == "app-launcher")
    return tr("Opens the Omarchy application drawer");
  if (id == "workspace-profiles")
    return tr("Launches saved app groups and reviews workspace placement");
  if (id == "window-layouts")
    return tr("Designs window zones with reviewed placement and restoration");
  if (id == "window-switcher")
    return tr("Cycles and focuses windows of the same application");
  if (id == "window-pinning")
    return tr("Reviews floating window pinning and restores previous state");
  if (id == "shortcut-guide")
    return tr("Opens searchable desktop keyboard shortcuts");
  if (id == "command-palette")
    return tr("Searches and runs Westfarthing tools, desktop actions, and quick calculations");
  if (id == "mouse-utilities")
    return tr("Relocates and locates the pointer across monitors and manages Hyprland cursor policy");
  if (id == "cross-computer-input")
    return tr("Shares keyboard and mouse across LAN computers over DTLS via lan-mouse");
  if (id == "keyboard-manager")
    return tr("Validates, trials, and saves desktop XKB keyboard profiles");
  if (id == "command-helper")
    return tr("Suggests installed commands and Arch packages for missing commands");
  if (id == "presentation-tools")
    return tr("Annotates and zooms frozen snapshots or live shares in a presentation window");
  if (id == "crop-preview")
    return tr("Shows cropped frozen images or experimental live screen shares");
  if (id == "screen-ruler")
    return tr("Measures pixel dimensions and diagonal distances on screenshots");
  if (id == "monitor-profiles")
    return tr("Reads and applies reviewed DDC monitor controls and profiles");
  if (id == "theme-scheduler")
    return tr("Schedules daily light and dark Omarchy theme switches");
  if (id == "desktop-settings")
    return tr("Edits Omarchy themes, desktop settings, defaults, and profiles");
  if (id == "environment-profiles")
    return tr("Launches apps or terminals with child-only environment profiles");
  if (id == "hosts-editor")
    return tr("Validates and saves /etc/hosts with backups and guarded restore");
  return {};
}

QList<SuiteToolInfo> SuiteRegistry::definitions() {
  return {
      {"awake", "Owl", "system-settings", "westfarthing-dunhere", "--window", {}, {"westfarthing"}, {}, false, false, true, false, false, false, false},
      {"color-picker", "Chameleon", "clipboard-text", "westfarthing-niphredil", "--colors", {"colors"}, {"westfarthing"}, {"hyprpicker"}, true, false, false, false, false, false, false},
      {"text-extractor", "Raven", "clipboard-text", "westfarthing-angerthas", "--ocr", {"ocr-check", "ocr"}, {"westfarthing", "tesseract"}, {"omarchy", "omarchy-capture-text", "hyprpicker", "slurp", "grim", "wl-copy"}, false, false, false, false, false, true, false},
      {"clipboard-tools", "Raccoon", "clipboard-text", "westfarthing-raccoon", "--clipboard", {"transform"}, {"westfarthing"}, {}, true, false, false, false, false, false, false},
      {"accent-picker", "Lark", "clipboard-text", "westfarthing-lark", "--accents", {"accents"}, {"westfarthing"}, {}, true, false, false, false, false, false, false},
      {"quick-preview", "Lynx", "files", "westfarthing-lynx", "--preview", {}, {"westfarthing", "sushi"}, {"strata", "folio"}, true, false, true, true, false, false, false},
      {"bulk-rename", "Otter", "files", "westfarthing-dirhaval", "--rename", {"rename-preview"}, {"westfarthing"}, {}, false, false, false, true, false, false, false},
      {"image-resizer", "Pufferfish", "files", "westfarthing-hirilorn", "--resize", {"resize-preview"}, {"westfarthing"}, {}, false, false, false, true, false, false, false},
      {"file-templates", "Beaver", "files", "westfarthing-enerdhil", "--templates", {}, {"westfarthing"}, {}, false, false, false, true, false, false, false},
      {"file-inspector", "Falcon", "files", "westfarthing-mablung", "--inspect", {"inspect"}, {"westfarthing"}, {}, false, false, false, false, false, false, false},
      {"registry-preview", "Woodpecker", "files", "westfarthing-woodpecker", "--registry", {"registry-check"}, {"westfarthing"}, {}, false, false, false, true, false, false, false},
      {"app-launcher", "Firefly", "windows", "westfarthing-ost-in-edhil", "", {}, {"omarchy-shell", "qs"}, {}, true, true, false, false, false, false, false},
      {"workspace-profiles", "Squirrel", "windows", "westfarthing-squirrel", "--workspaces", {"workspace-profile-check"}, {"westfarthing", "hyprctl", "omarchy"}, {}, true, true, false, false, false, false, false},
      {"window-layouts", "Hermit Crab", "windows", "westfarthing-hermit-crab", "--layouts", {"layout-check"}, {"westfarthing", "hyprctl"}, {}, true, true, false, false, false, false, false},
      {"window-switcher", "Swift", "windows", "westfarthing-swift", "--switcher", {"window-cycle"}, {"westfarthing", "hyprctl"}, {}, true, true, false, false, false, false, false},
      {"window-pinning", "Porcupine", "windows", "westfarthing-porcupine", "--pinning", {}, {"westfarthing", "hyprctl"}, {}, true, true, false, false, false, false, false},
      {"shortcut-guide", "Meerkat", "input", "westfarthing-pengolodh", "--shortcuts", {"shortcuts"}, {"westfarthing"}, {"omarchy", "omarchy-menu-keybindings", "hyprctl"}, true, true, false, false, false, false, false},
      {"command-palette", "Magpie", "input", "westfarthing-magpie", "--palette", {"commands"}, {"westfarthing"}, {"omarchy-menu"}, false, false, false, false, false, false, false},
      {"mouse-utilities", "Jerboa", "input", "westfarthing-jerboa", "--mouse", {"mouse-status", "mouse-jump"}, {"westfarthing", "hyprctl"}, {}, true, true, false, false, false, false, false},
      {"cross-computer-input", "Albatross", "input", "westfarthing-albatross", "--input-share", {"input-share-check"}, {"westfarthing"}, {"lan-mouse", "deskflow", "input-leap"}, true, false, false, false, false, false, false},
      {"keyboard-manager", "Wren", "input", "westfarthing-wren", "--keyboard", {"keyboard-check"}, {"westfarthing", "hyprctl", "xkbcomp"}, {}, true, true, false, false, false, false, false},
      {"command-helper", "Fox", "input", "", "", {"command-not-found"}, {"westfarthing"}, {"pacman"}, false, false, false, false, false, false, false},
      {"presentation-tools", "Dragonfly", "displays", "westfarthing-dragonfly", "--present", {}, {"westfarthing"}, {}, true, false, true, true, true, false, false},
      {"crop-preview", "Hummingbird", "displays", "westfarthing-hummingbird", "--crop", {}, {"westfarthing"}, {}, true, false, true, true, true, false, false},
      {"screen-ruler", "Mantis", "displays", "westfarthing-mantis", "--ruler", {}, {"westfarthing"}, {}, true, false, true, true, false, false, false},
      {"monitor-profiles", "Cuttlefish", "displays", "westfarthing-cuttlefish", "--monitors", {"monitor-profile-check"}, {"westfarthing", "ddcutil"}, {"hyprctl"}, false, false, false, false, false, false, false},
      {"theme-scheduler", "Moth", "displays", "westfarthing-moth", "--theme-scheduler", {"theme-tick", "theme-schedule-check"}, {"westfarthing", "omarchy", "systemctl"}, {}, false, false, true, false, false, false, true},
      {"desktop-settings", "Bowerbird", "system-settings", "westfarthing-bowerbird", "--settings", {"settings-check"}, {"westfarthing", "omarchy"}, {}, true, true, false, false, false, false, false},
      {"environment-profiles", "Gecko", "system-settings", "westfarthing-gecko", "--environment", {"environment-check"}, {"westfarthing"}, {}, false, false, false, false, false, false, false},
      {"hosts-editor", "Badger", "system-settings", "westfarthing-badger", "--hosts", {"hosts-check"}, {"westfarthing"}, {"pkexec", "westfarthing-hosts-save"}, false, false, false, false, false, false, false},
  };
}

QJsonObject SuiteRegistry::evaluateSession(const SuiteEnvironment &env) {
  const QString runtime = env.envVar("XDG_RUNTIME_DIR");
  const QString waylandDisplay = env.envVar("WAYLAND_DISPLAY");
  const bool waylandReady =
      !waylandDisplay.isEmpty() &&
      (QDir::isAbsolutePath(waylandDisplay)
           ? env.pathExists(waylandDisplay)
           : (!runtime.isEmpty() &&
              env.pathExists(runtime + "/" + waylandDisplay)));

  const QString hyprSig = env.envVar("HYPRLAND_INSTANCE_SIGNATURE");
  const bool hyprSocket =
      !hyprSig.isEmpty() &&
      ((!runtime.isEmpty() &&
        env.pathExists(runtime + "/hypr/" + hyprSig + "/.socket.sock")) ||
       env.pathExists("/tmp/hypr/" + hyprSig + "/.socket.sock"));

  const bool pipewireReady =
      !runtime.isEmpty() && env.pathExists(runtime + "/pipewire-0");
  const bool systemdUserReady =
      !runtime.isEmpty() && env.pathExists(runtime + "/systemd/private");

  QString ocrRequested = env.envVar("OMARCHY_OCR_LANGS").trimmed();
  if (ocrRequested.isEmpty())
    ocrRequested = QStringLiteral("eng");
  const QStringList requestedLangs =
      ocrRequested.split('+', Qt::SkipEmptyParts);
  const QStringList installedLangs = env.ocrLanguages ? env.ocrLanguages() : QStringList();
  QStringList missingLangs;
  for (const auto &lang : requestedLangs) {
    if (!installedLangs.contains(lang.trimmed()))
      missingLangs.append(lang.trimmed());
  }

  return {
      {"wayland", waylandReady},
      {"hyprland", hyprSocket},
      {"sessionBus", env.sessionBusConnected},
      {"desktopPortal", env.desktopPortalAvailable},
      {"pipewire", pipewireReady},
      {"systemdUser", systemdUserReady},
      {"ocrRequestedLanguages", QJsonArray::fromStringList(requestedLangs)},
      {"ocrInstalledLanguages", QJsonArray::fromStringList(installedLangs)},
      {"ocrMissingLanguages", QJsonArray::fromStringList(missingLangs)},
      {"ocrReady", missingLangs.isEmpty() && !installedLangs.isEmpty()},
  };
}

QJsonArray SuiteRegistry::catalog(const SuiteEnvironment &env) {
  const QJsonObject session = evaluateSession(env);
  QJsonArray out;
  for (const auto &tool : definitions()) {
    QStringList missingExecs;
    for (const auto &prog : tool.requiredExecutables) {
      if (!env.findExecutable || env.findExecutable(prog).isEmpty())
        missingExecs.append(prog);
    }
    QStringList missingOptional;
    for (const auto &prog : tool.optionalExecutables) {
      if (!env.findExecutable || env.findExecutable(prog).isEmpty())
        missingOptional.append(prog);
    }
    QStringList sessionIssues;
    if (tool.needsWayland && !session["wayland"].toBool())
      sessionIssues.append(QStringLiteral("wayland-session"));
    if (tool.needsHyprland && !session["hyprland"].toBool())
      sessionIssues.append(QStringLiteral("hyprland-session"));
    if (tool.needsSessionBus && !session["sessionBus"].toBool())
      sessionIssues.append(QStringLiteral("dbus-session"));
    if (tool.needsPortal && !session["desktopPortal"].toBool())
      sessionIssues.append(QStringLiteral("desktop-portal"));
    if (tool.needsPipeWire && !session["pipewire"].toBool())
      sessionIssues.append(QStringLiteral("pipewire"));
    if (tool.needsSystemdUser && !session["systemdUser"].toBool())
      sessionIssues.append(QStringLiteral("systemd-user"));
    if (tool.needsOcrData && !session["ocrReady"].toBool())
      sessionIssues.append(QStringLiteral("ocr-language-data"));

    const bool executablesReady = missingExecs.isEmpty();
    const bool ready = executablesReady && sessionIssues.isEmpty();

    out.append(QJsonObject{
        {"id", tool.id},
        {"animal", tool.animal},
        {"name", toolTitle(tool.id)},
        {"summary", toolSummary(tool.id)},
        {"category", tool.categoryId},
        {"categoryName", categoryTitle(tool.categoryId)},
        {"desktopEntry", tool.desktopId},
        {"cliFlag", tool.cliFlag},
        {"headlessCommands", QJsonArray::fromStringList(tool.headlessCommands)},
        {"executablesAvailable", executablesReady},
        {"missingExecutables", QJsonArray::fromStringList(missingExecs)},
        {"missingOptionalExecutables",
         QJsonArray::fromStringList(missingOptional)},
        {"sessionIssues", QJsonArray::fromStringList(sessionIssues)},
        {"ready", ready},
    });
  }
  return out;
}

QJsonObject SuiteRegistry::report(const SuiteEnvironment &env) {
  return {
      {"session", evaluateSession(env)},
      {"tools", catalog(env)},
  };
}
