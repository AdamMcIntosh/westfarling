#include "tray.h"
#include "backend.h"
#include "translator.h"
#include <QApplication>
#include <QLocale>

Tray::Tray(Backend &backend, Translator &translator) : m_backend(backend) {
    m_icon.setIcon(QApplication::windowIcon());
    m_icon.setContextMenu(&m_menu);
    m_toolsHeading = m_menu.addSection(QString());
    m_palette = m_menu.addAction(QString(), this, &Tray::paletteRequested);
    m_palette->setObjectName("command-palette");
    m_clipboardMenu = m_menu.addMenu(QString());
    m_clipboardMenu->setObjectName("menu-clipboard-text");
    m_filesMenu = m_menu.addMenu(QString());
    m_filesMenu->setObjectName("menu-files");
    m_windowsMenu = m_menu.addMenu(QString());
    m_windowsMenu->setObjectName("menu-windows");
    m_inputMenu = m_menu.addMenu(QString());
    m_inputMenu->setObjectName("menu-input");
    m_displaysMenu = m_menu.addMenu(QString());
    m_displaysMenu->setObjectName("menu-displays");
    m_systemMenu = m_menu.addMenu(QString());
    m_systemMenu->setObjectName("menu-system-settings");

    auto menuForProvider = [&](const QString &id) -> QMenu * {
        if (id == "color-picker" || id == "text-extractor") return m_clipboardMenu;
        if (id == "shortcut-guide") return m_inputMenu;
        if (id == "app-launcher") return m_windowsMenu;
        return &m_menu;
    };
    for (const auto &entry : m_utilities.entries()) {
        auto *action = menuForProvider(entry.id)->addAction(QString());
        action->setObjectName(entry.id);
        connect(action, &QAction::triggered, this, [this, id = entry.id] {
            if (id == "color-picker") emit colorsRequested();
            else if (id == "text-extractor") emit ocrRequested();
            else if (id == "shortcut-guide") emit shortcutsRequested();
            else m_utilities.launch(id);
        });
        m_tools.append(action);
    }
    m_clipboard = m_clipboardMenu->addAction(QString(), this, &Tray::clipboardRequested);
    m_clipboard->setObjectName("clipboard-tools");
    m_accents = m_clipboardMenu->addAction(QString(), this, &Tray::accentsRequested);
    m_accents->setObjectName("accent-picker");

    m_preview = m_filesMenu->addAction(QString(), this, &Tray::previewRequested);
    m_preview->setObjectName("quick-preview");
    m_rename = m_filesMenu->addAction(QString(), this, &Tray::renameRequested);
    m_rename->setObjectName("bulk-rename");
    m_resize = m_filesMenu->addAction(QString(), this, &Tray::resizeRequested);
    m_resize->setObjectName("image-resizer");
    m_templates = m_filesMenu->addAction(QString(), this, &Tray::templatesRequested);
    m_templates->setObjectName("file-templates");
    m_inspector = m_filesMenu->addAction(QString(), this, &Tray::inspectRequested);
    m_inspector->setObjectName("file-inspector");
    m_registry = m_filesMenu->addAction(QString(), this, &Tray::registryRequested);
    m_registry->setObjectName("registry-preview");

    m_workspaces = m_windowsMenu->addAction(QString(), this, &Tray::workspacesRequested);
    m_workspaces->setObjectName("workspace-profiles");
    m_layouts = m_windowsMenu->addAction(QString(), this, &Tray::layoutsRequested);
    m_layouts->setObjectName("window-layouts");
    m_switcher = m_windowsMenu->addAction(QString(), this, &Tray::switcherRequested);
    m_switcher->setObjectName("window-switcher");
    m_pinning = m_windowsMenu->addAction(QString(), this, &Tray::pinningRequested);
    m_pinning->setObjectName("window-pinning");

    m_mouse = m_inputMenu->addAction(QString(), this, &Tray::mouseRequested);
    m_mouse->setObjectName("mouse-utilities");
    m_inputShare = m_inputMenu->addAction(QString(), this, &Tray::inputShareRequested);
    m_inputShare->setObjectName("cross-computer-input");
    m_keyboard = m_inputMenu->addAction(QString(), this, &Tray::keyboardRequested);
    m_keyboard->setObjectName("keyboard-manager");

    m_present = m_displaysMenu->addAction(QString(), this, &Tray::presentRequested);
    m_present->setObjectName("presentation-tools");
    m_crop = m_displaysMenu->addAction(QString(), this, &Tray::cropRequested);
    m_crop->setObjectName("crop-preview");
    m_ruler = m_displaysMenu->addAction(QString(), this, &Tray::rulerRequested);
    m_ruler->setObjectName("screen-ruler");
    m_monitors = m_displaysMenu->addAction(QString(), this, &Tray::monitorsRequested);
    m_monitors->setObjectName("monitor-profiles");
    m_scheduler = m_displaysMenu->addAction(QString(), this, &Tray::schedulerRequested);
    m_scheduler->setObjectName("theme-scheduler");

    m_settings = m_systemMenu->addAction(QString(), this, &Tray::settingsRequested);
    m_settings->setObjectName("desktop-settings");
    m_environment = m_systemMenu->addAction(QString(), this, &Tray::environmentRequested);
    m_environment->setObjectName("environment-profiles");
    m_hosts = m_systemMenu->addAction(QString(), this, &Tray::hostsRequested);
    m_hosts->setObjectName("hosts-editor");
    m_toolError = m_menu.addAction(QString());
    m_toolError->setEnabled(false);
    m_toolError->setVisible(false);
    m_clearError = m_menu.addAction(QString(), this, [this] {
        m_toolError->setVisible(false);
        m_clearError->setVisible(false);
    });
    m_clearError->setVisible(false);
    connect(&m_utilities, &Utilities::failed, this, [this](const QString &message) {
        m_toolError->setText(message);
        m_toolError->setVisible(true);
        m_clearError->setVisible(true);
        m_icon.showMessage(QStringLiteral("Westfarthing"), message, QSystemTrayIcon::Warning);
    });
    connect(&m_utilities, &Utilities::changed, this, &Tray::refresh);
    connect(&m_menu, &QMenu::aboutToShow, this, &Tray::refresh);
    m_awakeHeading = m_menu.addSection(QString());
    m_status = m_menu.addAction(QString());
    m_status->setEnabled(false);
    m_end = m_menu.addAction(QString());
    m_end->setEnabled(false);
    m_error = m_menu.addAction(QString());
    m_error->setEnabled(false);
    m_menu.addSeparator();
    for (int seconds : {1800, 3600, 7200, 0}) {
        auto *action = m_menu.addAction(QString());
        action->setData(seconds);
        connect(action, &QAction::triggered, this, [this, seconds] { m_backend.start(seconds); });
        m_durations.append(action);
    }
    m_stop = m_menu.addAction(QString(), &backend, &Backend::stop);
    m_menu.addSeparator();
    m_quit = m_menu.addAction(QString(), qApp, &QApplication::quit);
    connect(&backend, &Backend::changed, this, &Tray::refresh);
    connect(&translator, &Translator::changed, this, &Tray::refresh);
    refresh();
}

void Tray::refresh() {
    m_toolsHeading->setText(tr("Tools"));
    m_palette->setText(tr("Magpie — Command Palette"));
    m_mouse->setText(tr("Jerboa — Mouse Utilities"));
    m_inputShare->setText(tr("Albatross — Cross-Computer Input"));
    m_clipboardMenu->setTitle(tr("Clipboard & Text").replace("&", "&&"));
    m_filesMenu->setTitle(tr("Files"));
    m_windowsMenu->setTitle(tr("Windows"));
    m_inputMenu->setTitle(tr("Input"));
    m_displaysMenu->setTitle(tr("Displays"));
    m_systemMenu->setTitle(tr("System & Settings").replace("&", "&&"));
    m_present->setText(tr("Dragonfly — Presentation Tools"));
    m_crop->setText(tr("Hummingbird — Crop Preview"));
    m_ruler->setText(tr("Mantis — Screen Ruler"));
    m_accents->setText(tr("Lark — Accent Picker"));
    m_keyboard->setText(tr("Wren — Keyboard Manager"));
    m_pinning->setText(tr("Porcupine — Window Pinning"));
    m_switcher->setText(tr("Swift — Window Switcher"));
    m_layouts->setText(tr("Hermit Crab — Window Layouts"));
    m_workspaces->setText(tr("Squirrel — Workspaces"));
    m_monitors->setText(tr("Cuttlefish — Monitor Profiles"));
    m_registry->setText(tr("Woodpecker — Registry Preview"));
    m_scheduler->setText(tr("Moth — Theme Scheduler"));
    m_hosts->setText(tr("Badger — Hosts Editor"));
    m_environment->setText(tr("Gecko — Environment Profiles"));
    m_settings->setText(tr("Bowerbird — Desktop Settings"));
    m_rename->setText(tr("Otter — Bulk Rename"));
    m_resize->setText(tr("Pufferfish — Image Resizer"));
    m_templates->setText(tr("Beaver — File Templates"));
    m_inspector->setText(tr("Falcon — File Inspector"));
    m_preview->setText(tr("Lynx — Quick Preview"));
    m_clipboard->setText(tr("Raccoon — Clipboard Tools"));
    m_awakeHeading->setText(tr("Owl"));
    m_clearError->setText(tr("Dismiss error"));
    const auto &entries = m_utilities.entries();
    for (int i = 0; i < entries.size(); ++i) {
        const auto &entry = entries[i];
        const auto missing = m_utilities.missing(entry);
        const bool busy = m_utilities.running(entry.id);
        QString label = m_utilities.name(entry);
        if (!missing.isEmpty()) label = tr("%1 — missing: %2").arg(label, missing.join(", "));
        else if (busy) label = tr("%1 — running").arg(label);
        m_tools[i]->setText(label);
        m_tools[i]->setEnabled(missing.isEmpty() && !busy);
    }
    const bool running = m_backend.active() || m_backend.busy();
    const QString status = m_backend.busy() ? tr("Starting…")
        : m_backend.active() ? tr("Keeping watch") : tr("Owl is off");
    m_status->setText(status);
    const QString end = m_backend.endsAt().isValid()
        ? tr("Ends at %1").arg(QLocale().toString(m_backend.endsAt().time(), QLocale::ShortFormat))
        : tr("Indefinitely");
    m_end->setText(end);
    m_end->setVisible(m_backend.active());
    m_error->setText(m_backend.error());
    m_error->setVisible(!m_backend.error().isEmpty());
    const QStringList labels{tr("30 minutes"), tr("1 hour"), tr("2 hours"), tr("Indefinitely")};
    for (int i = 0; i < m_durations.size(); ++i) {
        m_durations[i]->setText(tr("Start Owl") + QStringLiteral(" — ") + labels[i]);
        m_durations[i]->setEnabled(!running);
    }
    m_stop->setText(tr("Stop Owl"));
    m_stop->setEnabled(running);
    m_quit->setText(tr("Quit"));
    m_icon.setToolTip(QStringLiteral("Westfarthing — ") + status
                      + (m_backend.active() ? QStringLiteral("\n") + end : QString())
                      + (m_backend.error().isEmpty() ? QString() : QStringLiteral("\n") + m_backend.error()));
    if (!m_backend.error().isEmpty() && m_backend.error() != m_lastError)
        m_icon.showMessage(tr("Owl"), m_backend.error(), QSystemTrayIcon::Warning);
    m_lastError = m_backend.error();
}
