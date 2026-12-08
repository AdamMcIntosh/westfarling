#include "workspacescene.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QRegularExpression>
#include <QSet>
#include <limits>

namespace {
bool integer(const QVariant &v, int min, int max) {
  return v.metaType().id() != QMetaType::QString &&
         v.metaType().id() != QMetaType::Bool && v.canConvert<double>() &&
         v.toDouble() == v.toInt() && v.toInt() >= min && v.toInt() <= max;
}
bool safeText(const QString &s, int max) {
  return !s.isEmpty() && s.size() <= max &&
         !s.contains(QRegularExpression("[\\x00-\\x1f\\x7f]"));
}
bool address(const QString &s) {
  return QRegularExpression("^0x[0-9a-fA-F]{1,16}$").match(s).hasMatch();
}
} // namespace
QString WorkspaceScene::validate(const QVariantMap &p) {
  if (p.keys() != QStringList{"entries", "name", "schema"} ||
      !integer(p["schema"], 1, 1) ||
      p["name"].metaType().id() != QMetaType::QString ||
      !safeText(p["name"].toString().trimmed(), 80) ||
      p["entries"].metaType().id() != QMetaType::QVariantList)
    return QObject::tr("Invalid workspace profile format.");
  const auto entries = p["entries"].toList();
  if (entries.isEmpty() || entries.size() > 12)
    return QObject::tr("Choose between one and twelve applications.");
  QSet<QString> ids, classes;
  for (const auto &value : entries) {
    const auto row = value.toMap();
    const auto id = row["desktop"].toString(), cls = row["class"].toString(),
               target = row["target"].toString();
    if (row.keys() != QStringList{"class", "desktop", "target"} ||
        !QRegularExpression("^[A-Za-z0-9_.-]{1,240}\\.desktop$")
             .match(id)
             .hasMatch() ||
        ids.contains(id))
      return QObject::tr(
          "Use a unique installed desktop application for each row.");
    ids.insert(id);
    for (const auto &key : {"desktop", "class", "target"})
      if (row[key].metaType().id() != QMetaType::QString)
        return QObject::tr("Workspace entry fields must be text.");
    if ((!cls.isEmpty() && (!safeText(cls, 256) || classes.contains(cls))) ||
        (!target.isEmpty() && (!safeText(target, 1024) || cls.isEmpty())))
      return QObject::tr(
          "Placement needs a unique exact window class and a valid target.");
    if (!cls.isEmpty())
      classes.insert(cls);
  }
  return {};
}
QVariantList WorkspaceScene::targets(const QByteArray &mapping,
                                     const QVariantList &monitors) {
  QVariantList result;
  if (mapping.size() > 65536)
    return result;
  QSet<QString> connected;
  for (const auto &v : monitors) {
    const auto m = v.toMap();
    if (!m["disabled"].toBool())
      connected.insert(m["name"].toString());
  }
  QSet<int> blocks;
  QSet<QString> identities;
  for (const auto &line : QString::fromUtf8(mapping).split('\n')) {
    if (line.isEmpty())
      continue;
    const auto fields = line.split('\t');
    bool ok = false;
    const int block = fields.value(0).toInt(&ok);
    if (fields.size() != 3 || !ok || block < 0 || block > 100000 ||
        !safeText(fields[2], 512) || blocks.contains(block) ||
        identities.contains(fields[2]))
      return {};
    blocks.insert(block);
    identities.insert(fields[2]);
    if (!connected.contains(fields[1]) ||
        !QRegularExpression("^[A-Za-z0-9_.-]{1,128}$")
             .match(fields[1])
             .hasMatch())
      continue;
    for (int slot = 1; slot <= 10; ++slot)
      result << QVariantMap{
          {"key", fields[2] + "/" + QString::number(slot)},
          {"monitor", fields[1]},
          {"workspace", block * 10 + slot},
          {"slot", slot},
          {"label", QObject::tr("%1 · workspace %2").arg(fields[1]).arg(slot)}};
  }
  return result;
}
QVariantMap WorkspaceScene::target(const QVariantList &targets,
                                   const QString &key) {
  for (const auto &v : targets)
    if (v.toMap()["key"] == key)
      return v.toMap();
  return {};
}
QVariantMap WorkspaceScene::chooseWindow(const QVariantList &windows,
                                         const QString &cls,
                                         const QStringList &excluded) {
  QVariantMap best;
  int rank = std::numeric_limits<int>::max();
  if (cls.isEmpty())
    return best;
  for (const auto &v : windows) {
    const auto w = v.toMap();
    const auto addr = w["address"].toString();
    if (!w["mapped"].toBool() || w["hidden"].toBool() || !address(addr) ||
        excluded.contains(addr) || w["initialClass"].toString() != cls ||
        !integer(w["pid"], 1, std::numeric_limits<int>::max()))
      continue;
    const int focus = w.value("focusHistoryID", -1).toInt();
    const int score = focus < 0 ? std::numeric_limits<int>::max() - 1 : focus;
    if (best.isEmpty() || score < rank) {
      best = w;
      rank = score;
    }
  }
  return best;
}
bool WorkspaceScene::sameWindow(const QVariantMap &expected,
                                const QVariantMap &actual) {
  return !expected.isEmpty() && address(expected["address"].toString()) &&
         expected["address"] == actual["address"] &&
         expected["pid"] == actual["pid"] &&
         expected["initialClass"] == actual["initialClass"] &&
         actual["mapped"].toBool() && !actual["hidden"].toBool();
}
QString WorkspaceScene::moveExpression(const QVariantMap &window,
                                       int workspace) {
  if (!address(window["address"].toString()) || workspace < 1 ||
      workspace > 1000010)
    return {};
  return QString("hl.dsp.window.move({ workspace = \"%1\", follow = false, "
                 "window = \"address:%2\" })")
      .arg(workspace)
      .arg(window["address"].toString());
}
QString WorkspaceScene::check(const QString &path) {
  QFile file(path);
  if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly))
    return QObject::tr("Cannot read the workspace profile.");
  auto bytes = file.read(65537);
  if (bytes.size() > 65536)
    return QObject::tr("Workspace profile exceeds 64 KiB.");
  return validate(QJsonDocument::fromJson(bytes).object().toVariantMap());
}
