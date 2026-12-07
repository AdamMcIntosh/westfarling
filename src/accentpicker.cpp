#include "accentpicker.h"
#include "accentcatalog.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
bool read(const QString &path, QStringList &favorites, QStringList &recent) {
  favorites.clear();
  recent.clear();
  if (QFileInfo(path).isSymLink())
    return false;
  if (!QFileInfo::exists(path))
    return true;
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly))
    return false;
  const auto data = f.read(16385);
  if (data.size() > 16384)
    return false;
  const auto doc = QJsonDocument::fromJson(data);
  if (!doc.isObject())
    return false;
  const auto o = doc.object();
  if (o["schema"].toInt() != 1 || !o["favorites"].isArray() ||
      !o["recent"].isArray() || o["favorites"].toArray().size() > 512 ||
      o["recent"].toArray().size() > 32)
    return false;
  for (const auto &key : {"favorites", "recent"})
    for (const auto &v : o[key].toArray()) {
      if (!v.isString() || !AccentCatalog::contains(v.toString()))
        return false;
      auto &list = QString(key) == "favorites" ? favorites : recent;
      if (!list.contains(v.toString()))
        list << v.toString();
    }
  return true;
}
} // namespace
AccentPicker::AccentPicker(QObject *parent)
    : AccentPicker(QStandardPaths::writableLocation(
                       QStandardPaths::GenericDataLocation) +
                       "/westfarthing/lark/state.json",
                   "wl-copy", "/usr/share/X11/locale/en_US.UTF-8/Compose",
                   parent) {}
AccentPicker::AccentPicker(QString path, QString copyProgram,
                           QString composeFile, QObject *parent)
    : QObject(parent), m_path(std::move(path)), m_copy(std::move(copyProgram)),
      m_compose(std::move(composeFile)) {
  m_catalog = AccentCatalog::entries(m_compose);
  m_timer.setSingleShot(true);
  m_timer.setInterval(10000);
  connect(&m_timer, &QTimer::timeout, this, [this] {
    if (m_process) {
      m_status = "timeout";
      m_process->kill();
    }
  });
  reload();
}
void AccentPicker::retranslate() {
  m_catalog = AccentCatalog::entries(m_compose);
  emit changed();
}
QString AccentPicker::message() const {
  if (m_status == "copying")
    return tr("Copying character…");
  if (m_status == "copied")
    return tr("Copied %1. Paste it into your application.").arg(m_copied);
  if (m_status == "copy-history-failed")
    return tr("Copied %1, but recent characters could not be saved.")
        .arg(m_copied);
  if (m_status == "copy-failed")
    return tr("Could not copy the character. Check wl-clipboard and your "
              "Wayland session.");
  if (m_status == "timeout")
    return tr("Copy timed out. Check your Wayland clipboard provider.");
  if (m_status == "cancelled")
    return tr("Copy cancelled.");
  if (m_status == "storage-failed")
    return tr("Cannot read or save Lark favorites and history. The existing "
              "file was left unchanged.");
  return {};
}
QVariantList AccentPicker::results() const {
  auto rows = AccentCatalog::search(m_catalog, m_query);
  QVariantList result;
  if (m_view == 2) {
    for (const auto &character : m_recent)
      for (const auto &v : rows)
        if (v.toMap()["character"] == character) {
          auto row = v.toMap();
          row["favorite"] = m_favorites.contains(character);
          result << row;
        }
  } else
    for (const auto &v : rows) {
      auto row = v.toMap();
      const auto character = row["character"].toString();
      row["favorite"] = m_favorites.contains(character);
      if (m_view != 1 || m_favorites.contains(character))
        result << row;
    }
  return result;
}
void AccentPicker::search(const QString &query) {
  if (query == m_query)
    return;
  m_query = query.left(100);
  emit changed();
}
void AccentPicker::setView(int view) {
  if (view < 0 || view > 2 || view == m_view)
    return;
  m_view = view;
  emit changed();
}
void AccentPicker::reload() {
  if (busy())
    return;
  QStringList favorites, recent;
  if (!read(m_path, favorites, recent))
    m_status = "storage-failed";
  else {
    m_favorites = favorites;
    m_recent = recent;
    m_status.clear();
  }
  emit changed();
}
bool AccentPicker::update(const QString &operation, const QString &character) {
  if (!QDir().mkpath(QFileInfo(m_path).absolutePath()))
    return false;
  QLockFile lock(m_path + ".lock");
  if (!lock.tryLock())
    return false;
  QStringList favorites, recent;
  if (!read(m_path, favorites, recent))
    return false;
  if (operation == "favorite") {
    if (favorites.contains(character))
      favorites.removeAll(character);
    else {
      if (favorites.size() >= 512)
        return false;
      favorites << character;
    }
  }
  if (operation == "recent") {
    recent.removeAll(character);
    recent.prepend(character);
    while (recent.size() > 32)
      recent.removeLast();
  }
  if (operation == "clear")
    recent.clear();
  QSaveFile f(m_path);
  f.setDirectWriteFallback(false);
  const auto bytes =
      QJsonDocument(
          QJsonObject{{"schema", 1},
                      {"favorites", QJsonArray::fromStringList(favorites)},
                      {"recent", QJsonArray::fromStringList(recent)}})
          .toJson();
  if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() ||
      !f.commit())
    return false;
  m_favorites = favorites;
  m_recent = recent;
  return true;
}
void AccentPicker::toggleFavorite(const QString &character) {
  if (busy() || !AccentCatalog::contains(character))
    return;
  m_status = update("favorite", character) ? QString() : "storage-failed";
  emit changed();
}
void AccentPicker::clearRecent() {
  if (!busy()) {
    m_status = update("clear") ? QString() : "storage-failed";
    emit changed();
  }
}
void AccentPicker::cancel() {
  if (m_process) {
    m_status = "cancelled";
    m_process->kill();
  }
}
void AccentPicker::copy(const QString &character) {
  if (busy() || !AccentCatalog::contains(character))
    return;
  m_status = "copying";
  m_copied = character;
  m_locker = std::make_shared<QEventLoopLocker>();
  auto *process = new QProcess(this);
  m_process = process;
  process->setStandardOutputFile(QProcess::nullDevice());
  process->setStandardErrorFile(QProcess::nullDevice());
  auto finish = [this, process, character](int code,
                                           QProcess::ExitStatus status) {
    if (m_process != process)
      return;
    m_timer.stop();
    m_process = nullptr;
    process->deleteLater();
    if (m_status == "copying") {
      if (status != QProcess::NormalExit || code != 0)
        m_status = "copy-failed";
      else
        m_status =
            update("recent", character) ? "copied" : "copy-history-failed";
    }
    m_locker.reset();
    emit changed();
  };
  connect(process, &QProcess::started, process, [process, character] {
    process->write(character.toUtf8());
    process->closeWriteChannel();
  });
  connect(process, &QProcess::errorOccurred, this,
          [finish](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart)
              finish(-1, QProcess::CrashExit);
          });
  connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
          this, finish);
  m_timer.start();
  emit changed();
  process->start(m_copy, {"--type", "text/plain;charset=utf-8"});
}
