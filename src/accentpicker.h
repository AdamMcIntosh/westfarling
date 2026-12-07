#pragma once
#include <QEventLoopLocker>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantList>
#include <memory>
class AccentPicker : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList results READ results NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
public:
  explicit AccentPicker(QObject *parent = nullptr);
  AccentPicker(QString path, QString copyProgram, QString composeFile,
               QObject *parent = nullptr);
  QVariantList results() const;
  QString message() const;
  bool busy() const { return m_process != nullptr; }
  Q_INVOKABLE void search(const QString &query);
  Q_INVOKABLE void setView(int view);
  Q_INVOKABLE void toggleFavorite(const QString &character);
  Q_INVOKABLE void copy(const QString &character);
  Q_INVOKABLE void clearRecent();
  Q_INVOKABLE void reload();
  Q_INVOKABLE void cancel();
  void retranslate();
signals:
  void changed();

private:
  bool update(const QString &operation, const QString &character = {});
  QString m_path, m_copy, m_compose, m_query, m_status, m_copied;
  QVariantList m_catalog;
  QStringList m_favorites, m_recent;
  int m_view = 0;
  QProcess *m_process = nullptr;
  QTimer m_timer;
  std::shared_ptr<QEventLoopLocker> m_locker;
};
