#pragma once

#include <QMenu>
#include <QSystemTrayIcon>
#include "utilities.h"

class Backend;
class Translator;

class Tray : public QObject {
    Q_OBJECT
public:
    Tray(Backend &backend, Translator &translator);
    void show() { m_icon.show(); }
    QMenu &menu() { return m_menu; }
    Utilities &utilities() { return m_utilities; }
signals:
    void inputShareRequested();
    void mouseRequested();
    void paletteRequested();
    void ocrRequested();
    void shortcutsRequested();
    void presentRequested();
    void cropRequested();
    void rulerRequested();
    void accentsRequested();
    void keyboardRequested();
    void pinningRequested();
    void switcherRequested();
    void layoutsRequested();
    void workspacesRequested();
    void monitorsRequested();
    void registryRequested();
    void schedulerRequested();
    void hostsRequested();
    void environmentRequested();
    void settingsRequested();
    void renameRequested();
    void resizeRequested();
    void templatesRequested();
    void inspectRequested();
    void clipboardRequested();
    void colorsRequested();
    void previewRequested();
private:
    void refresh();
    Backend &m_backend;
    Utilities m_utilities;
    QMenu m_menu;
    QSystemTrayIcon m_icon;
    QMenu *m_clipboardMenu, *m_filesMenu, *m_windowsMenu, *m_inputMenu, *m_displaysMenu, *m_systemMenu;
    QAction *m_inputShare, *m_mouse, *m_palette, *m_present, *m_crop, *m_ruler, *m_accents, *m_keyboard, *m_pinning, *m_switcher, *m_layouts, *m_workspaces, *m_monitors, *m_registry, *m_scheduler, *m_hosts, *m_environment, *m_settings, *m_rename, *m_resize, *m_templates, *m_inspector, *m_clipboard, *m_preview;
    QAction *m_status, *m_end, *m_error, *m_stop, *m_quit;
    QList<QAction *> m_durations;
    QString m_lastError;
    QAction *m_toolsHeading, *m_awakeHeading, *m_toolError, *m_clearError;
    QList<QAction *> m_tools;
};
