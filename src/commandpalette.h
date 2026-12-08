#pragma once
#include "suiteregistry.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <functional>

class CommandPalette : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY changed)
  Q_PROPERTY(QString categoryFilter READ categoryFilter WRITE setCategoryFilter
                 NOTIFY changed)
  Q_PROPERTY(int selectedIndex READ selectedIndex WRITE setSelectedIndex NOTIFY
                 selectionChanged)
  Q_PROPERTY(QVariantList results READ results NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY messageChanged)
public:
  using Launcher =
      std::function<bool(const QString &program, const QStringList &args)>;

  explicit CommandPalette(QObject *parent = nullptr,
                          const QString &storePath = QString(),
                          SuiteEnvironment env = SuiteEnvironment(),
                          Launcher launcher = nullptr);
  ~CommandPalette() override = default;

  static QString defaultStorePath();
  static bool evaluateExpression(const QString &input, double *resultOut,
                                 QString *formattedOut);
  static QVariantList buildCatalog(const SuiteEnvironment &env,
                                   const QStringList &favorites = {},
                                   const QStringList &recent = {});
  static QVariantList filterCatalog(const QVariantList &catalog,
                                    const QString &query,
                                    const QString &categoryFilter = "all");
  static QJsonArray queryJson(const SuiteEnvironment &env,
                              const QString &query,
                              const QString &storePath = QString());

  QString query() const { return m_query; }
  void setQuery(const QString &query);
  QString categoryFilter() const { return m_categoryFilter; }
  void setCategoryFilter(const QString &category);
  int selectedIndex() const { return m_selectedIndex; }
  void setSelectedIndex(int index);
  QVariantList results() const { return m_results; }
  QString message() const { return m_message; }

  Q_INVOKABLE void refresh();
  Q_INVOKABLE void moveSelection(int delta);
  Q_INVOKABLE bool activateSelected();
  Q_INVOKABLE bool activateIndex(int index);
  Q_INVOKABLE void toggleFavoriteSelected();
  Q_INVOKABLE void toggleFavoriteId(const QString &id);

signals:
  void changed();
  void selectionChanged();
  void messageChanged();
  void toolWindowRequested(const QString &toolId);

private:
  void loadStore();
  bool saveStore();
  void rebuildResults();
  void recordRecent(const QString &id);

  QString m_storePath;
  SuiteEnvironment m_env;
  bool m_hasCustomEnv = false;
  Launcher m_launcher;
  QString m_query;
  QString m_categoryFilter = "all";
  QStringList m_favorites;
  QStringList m_recent;
  QVariantList m_catalog;
  QVariantList m_results;
  int m_selectedIndex = 0;
  QString m_message;
};
