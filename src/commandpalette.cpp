#include "commandpalette.h"
#include "colortools.h"
#include <QClipboard>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <cmath>

namespace {
struct ExprParser {
  QString src;
  int pos = 0;
  bool ok = true;

  void skipSpaces() {
    while (pos < src.size() && src[pos].isSpace())
      ++pos;
  }

  double parseExpression() {
    double v = parseTerm();
    while (ok) {
      skipSpaces();
      if (pos < src.size() && (src[pos] == '+' || src[pos] == '-')) {
        const QChar op = src[pos++];
        const double rhs = parseTerm();
        v = (op == '+') ? (v + rhs) : (v - rhs);
        if (!std::isfinite(v))
          ok = false;
      } else {
        break;
      }
    }
    return v;
  }

  double parseTerm() {
    double v = parseFactor();
    while (ok) {
      skipSpaces();
      if (pos < src.size() &&
          (src[pos] == '*' || src[pos] == '/' || src[pos] == '%')) {
        const QChar op = src[pos++];
        const double rhs = parseFactor();
        if ((op == '/' || op == '%') && std::abs(rhs) < 1e-15) {
          ok = false;
          return 0.0;
        }
        if (op == '*')
          v *= rhs;
        else if (op == '/')
          v /= rhs;
        else
          v = std::fmod(v, rhs);
        if (!std::isfinite(v))
          ok = false;
      } else {
        break;
      }
    }
    return v;
  }

  double parseFactor() {
    skipSpaces();
    if (pos >= src.size()) {
      ok = false;
      return 0.0;
    }
    if (src[pos] == '+' || src[pos] == '-') {
      const QChar sign = src[pos++];
      const double val = parseFactor();
      return sign == '-' ? -val : val;
    }
    if (src[pos] == '(') {
      ++pos;
      const double val = parseExpression();
      skipSpaces();
      if (pos >= src.size() || src[pos] != ')') {
        ok = false;
        return 0.0;
      }
      ++pos;
      return val;
    }
    const int start = pos;
    bool seenDot = false;
    while (pos < src.size() &&
           (src[pos].isDigit() || (!seenDot && src[pos] == '.'))) {
      if (src[pos] == '.')
        seenDot = true;
      ++pos;
    }
    if (pos == start) {
      ok = false;
      return 0.0;
    }
    bool convOk = false;
    const double number = src.mid(start, pos - start).toDouble(&convOk);
    if (!convOk || !std::isfinite(number)) {
      ok = false;
      return 0.0;
    }
    return number;
  }
};
} // namespace

QString CommandPalette::defaultStorePath() {
  return QStandardPaths::writableLocation(
             QStandardPaths::GenericDataLocation) +
         "/westfarthing/palette.json";
}

bool CommandPalette::evaluateExpression(const QString &input, double *resultOut,
                                        QString *formattedOut) {
  QString trimmed = input.trimmed();
  const bool explicitPrefix = trimmed.startsWith('=');
  if (explicitPrefix)
    trimmed = trimmed.mid(1).trimmed();
  if (trimmed.isEmpty() || trimmed.size() > 256)
    return false;

  // Without '=', require at least one binary operator so plain digits like "2"
  // still match tools/commands naturally alongside any calculation.
  if (!explicitPrefix) {
    bool hasOp = false;
    for (int i = 0; i < trimmed.size(); ++i) {
      const QChar c = trimmed[i];
      if ((c == '+' || c == '-' || c == '*' || c == '/' || c == '%') && i > 0)
        hasOp = true;
      else if (!c.isDigit() && !c.isSpace() && c != '.' && c != '(' &&
               c != ')' && c != '+' && c != '-')
        return false;
    }
    if (!hasOp)
      return false;
  }

  ExprParser parser{trimmed, 0, true};
  const double value = parser.parseExpression();
  parser.skipSpaces();
  if (!parser.ok || parser.pos != trimmed.size() || !std::isfinite(value))
    return false;

  const double clean = std::abs(value) < 1e-12 ? 0.0 : value;
  if (resultOut)
    *resultOut = clean;
  if (formattedOut)
    *formattedOut = QString::number(clean, 'g', 12);
  return true;
}

QVariantList CommandPalette::buildCatalog(const SuiteEnvironment &env,
                                          const QStringList &favorites,
                                          const QStringList &recent) {
  QVariantList out;
  const auto suiteCatalog = SuiteRegistry::catalog(env);

  for (const auto &v : suiteCatalog) {
    const auto obj = v.toObject();
    const QString id = obj["id"].toString();
    if (id == "command-palette")
      continue;
    const QString cliFlag = obj["cliFlag"].toString();
    const bool hasWindow = !cliFlag.isEmpty();
    if (!hasWindow && id != "app-launcher")
      continue;

    QString kind = hasWindow ? QStringLiteral("tool-window")
                             : QStringLiteral("external");
    QString program = hasWindow ? QStringLiteral("westfarthing")
                                : QStringLiteral("omarchy-shell");
    QStringList args = hasWindow ? QStringList{cliFlag}
                                 : QStringList{"omarchy.dock", "apps"};

    const QString actionId = QStringLiteral("open:") + id;
    out.append(QVariantMap{
        {"id", actionId},
        {"toolId", id},
        {"kind", kind},
        {"title", obj["name"].toString()},
        {"summary", obj["summary"].toString()},
        {"category", obj["category"].toString()},
        {"categoryName", obj["categoryName"].toString()},
        {"program", program},
        {"arguments", args},
        {"ready", obj["ready"].toBool()},
        {"executablesAvailable", obj["executablesAvailable"].toBool()},
        {"favorite", favorites.contains(actionId)},
        {"recentRank", recent.indexOf(actionId)},
    });
  }

  auto addQuickAction = [&](const QString &actionId, const QString &title,
                            const QString &summary, const QString &catId,
                            const QString &program, const QStringList &args,
                            const QStringList &deps) {
    bool execOk = true;
    for (const auto &dep : deps) {
      if (!env.findExecutable || env.findExecutable(dep).isEmpty()) {
        execOk = false;
        break;
      }
    }
    out.append(QVariantMap{
        {"id", actionId},
        {"toolId", QString()},
        {"kind", QStringLiteral("external")},
        {"title", title},
        {"summary", summary},
        {"category", catId},
        {"categoryName", SuiteRegistry::categoryTitle(catId)},
        {"program", program},
        {"arguments", args},
        {"ready", execOk},
        {"executablesAvailable", execOk},
        {"favorite", favorites.contains(actionId)},
        {"recentRank", recent.indexOf(actionId)},
    });
  };

  addQuickAction("action:swift-next",
                 tr("Swift — Cycle to Next Same-App Window"),
                 tr("Focuses the next window belonging to the active application"),
                 "windows", "westfarthing", {"window-cycle"},
                 {"westfarthing", "hyprctl"});
  addQuickAction("action:swift-prev",
                 tr("Swift — Cycle to Previous Same-App Window"),
                 tr("Focuses the previous window belonging to the active application"),
                 "windows", "westfarthing", {"window-cycle", "--previous"},
                 {"westfarthing", "hyprctl"});
  addQuickAction("action:raven-region-ocr",
                 tr("Raven — Quick Region OCR to Clipboard"),
                 tr("Runs Omarchy frozen-screen region OCR directly to the clipboard"),
                 "clipboard-text", "omarchy", {"capture", "text"},
                 {"omarchy", "omarchy-capture-text", "tesseract", "wl-copy"});
  addQuickAction("action:chameleon-pick",
                 tr("Chameleon — Quick Pick Color to Clipboard"),
                 tr("Picks one screen pixel HEX color with hyprpicker"),
                 "clipboard-text", "hyprpicker", {"-a"}, {"hyprpicker"});
  addQuickAction("action:moth-tick",
                 tr("Moth — Evaluate Scheduled Theme Now"),
                 tr("Applies the scheduled light or dark theme immediately if enabled"),
                 "displays", "westfarthing", {"theme-tick"},
                 {"westfarthing", "omarchy"});
  addQuickAction("action:omarchy-menu",
                 tr("Omarchy — Open Desktop Menu"),
                 tr("Opens Omarchy's native system and command menu"),
                 "system-settings", "omarchy-menu", {}, {"omarchy-menu"});
  addQuickAction("action:omarchy-keybindings",
                 tr("Meerkat — Open Omarchy Keybindings Overlay"),
                 tr("Launches Omarchy's interactive desktop shortcut menu"),
                 "input", "omarchy", {"menu", "keybindings"},
                 {"omarchy", "omarchy-menu-keybindings"});

  return out;
}

QVariantList CommandPalette::filterCatalog(const QVariantList &catalog,
                                           const QString &query,
                                           const QString &categoryFilter) {
  QVariantList matched;
  const QString q = query.trimmed();
  const QString lower = q.toLower();

  // Instant built-in helpers: arithmetic calculation and HEX color description.
  double calcVal = 0.0;
  QString calcText;
  if (!q.isEmpty() && evaluateExpression(q, &calcVal, &calcText)) {
    matched.append(QVariantMap{
        {"id", QStringLiteral("instant:calc")},
        {"toolId", QString()},
        {"kind", QStringLiteral("copy-text")},
        {"copyValue", calcText},
        {"title", tr("Copy calculation: %1").arg(calcText)},
        {"summary", tr("Evaluated %1 — press Enter to copy").arg(q)},
        {"category", QStringLiteral("clipboard-text")},
        {"categoryName", SuiteRegistry::categoryTitle("clipboard-text")},
        {"ready", true},
        {"executablesAvailable", true},
        {"favorite", false},
        {"recentRank", -1},
        {"score", 10000},
    });
  }

  QString colorCandidate = q;
  if (!colorCandidate.startsWith('#') && colorCandidate.size() == 6)
    colorCandidate.prepend('#');
  const auto colorFormats = ColorTools::describe(colorCandidate);
  if (!colorFormats.isEmpty()) {
    const QString hex = colorFormats["hex"].toString();
    const QString rgb = colorFormats["rgb"].toString();
    const QString hsl = colorFormats["hsl"].toString();
    matched.append(QVariantMap{
        {"id", QStringLiteral("instant:color")},
        {"toolId", QString()},
        {"kind", QStringLiteral("copy-text")},
        {"copyValue", hex},
        {"title", tr("Copy color %1").arg(hex)},
        {"summary", QString("%1 · %2").arg(rgb, hsl)},
        {"category", QStringLiteral("clipboard-text")},
        {"categoryName", SuiteRegistry::categoryTitle("clipboard-text")},
        {"ready", true},
        {"executablesAvailable", true},
        {"favorite", false},
        {"recentRank", -1},
        {"score", 9500},
    });
  }

  struct Ranked {
    int score;
    QVariantMap item;
  };
  QList<Ranked> ranked;

  for (const auto &v : catalog) {
    const auto item = v.toMap();
    if (categoryFilter != "all" &&
        item["category"].toString() != categoryFilter)
      continue;

    const QString title = item["title"].toString();
    const QString summary = item["summary"].toString();
    const QString catName = item["categoryName"].toString();
    const QString id = item["id"].toString();
    const QString lowerTitle = title.toLower();
    const QString lowerSummary = summary.toLower();

    int score = 0;
    if (lower.isEmpty()) {
      if (item["favorite"].toBool())
        score += 500;
      const int rec = item["recentRank"].toInt();
      if (rec >= 0)
        score += std::max(10, 300 - rec * 20);
    } else {
      if (lowerTitle.startsWith(lower))
        score += 800;
      else if (lowerTitle.contains(lower))
        score += 500;
      else if (id.toLower().contains(lower))
        score += 350;
      else if (lowerSummary.contains(lower) ||
               catName.toLower().contains(lower))
        score += 200;
      else
        continue;
      if (item["favorite"].toBool())
        score += 100;
    }
    ranked.append({score, item});
  }

  std::stable_sort(ranked.begin(), ranked.end(),
                   [](const Ranked &a, const Ranked &b) {
                     return a.score > b.score;
                   });
  for (const auto &r : ranked)
    matched.append(r.item);
  return matched;
}

QJsonArray CommandPalette::queryJson(const SuiteEnvironment &env,
                                     const QString &query,
                                     const QString &storePath) {
  QStringList favs, rec;
  const QString path = storePath.isEmpty() ? defaultStorePath() : storePath;
  QFile f(path);
  if (f.open(QIODevice::ReadOnly)) {
    const auto obj = QJsonDocument::fromJson(f.read(131072)).object();
    for (const auto &v : obj["favorites"].toArray())
      favs.append(v.toString());
    for (const auto &v : obj["recent"].toArray())
      rec.append(v.toString());
  }
  const auto items = filterCatalog(buildCatalog(env, favs, rec), query);
  QJsonArray arr;
  for (const auto &v : items)
    arr.append(QJsonObject::fromVariantMap(v.toMap()));
  return arr;
}

CommandPalette::CommandPalette(QObject *parent, const QString &storePath,
                               SuiteEnvironment env, Launcher launcher)
    : QObject(parent),
      m_storePath(storePath.isEmpty() ? defaultStorePath() : storePath),
      m_env(std::move(env)),
      m_hasCustomEnv(bool(m_env.findExecutable)),
      m_launcher(std::move(launcher)) {
  if (!m_launcher) {
    m_launcher = [](const QString &program, const QStringList &args) {
      QString exe = program;
      if (program == "westfarthing") {
        const QString sibling =
            QCoreApplication::applicationDirPath() + "/westfarthing";
        if (QFileInfo(sibling).isExecutable())
          exe = sibling;
      } else {
        exe = QStandardPaths::findExecutable(program);
      }
      if (exe.isEmpty())
        return false;
      return QProcess::startDetached(exe, args);
    };
  }
  loadStore();
}

void CommandPalette::loadStore() {
  m_favorites.clear();
  m_recent.clear();
  QFile f(m_storePath);
  if (!f.exists() || !f.open(QIODevice::ReadOnly))
    return;
  const auto obj = QJsonDocument::fromJson(f.read(131072)).object();
  for (const auto &v : obj["favorites"].toArray()) {
    const QString s = v.toString().trimmed();
    if (!s.isEmpty() && !m_favorites.contains(s) && m_favorites.size() < 100)
      m_favorites.append(s);
  }
  for (const auto &v : obj["recent"].toArray()) {
    const QString s = v.toString().trimmed();
    if (!s.isEmpty() && !m_recent.contains(s) && m_recent.size() < 30)
      m_recent.append(s);
  }
}

bool CommandPalette::saveStore() {
  QFileInfo info(m_storePath);
  if (!QDir().mkpath(info.absolutePath()))
    return false;
  QSaveFile out(m_storePath);
  out.setDirectWriteFallback(false);
  if (!out.open(QIODevice::WriteOnly))
    return false;
  const QJsonObject root{
      {"favorites", QJsonArray::fromStringList(m_favorites)},
      {"recent", QJsonArray::fromStringList(m_recent)},
  };
  out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
  return out.commit();
}

void CommandPalette::refresh() {
  loadStore();
  const SuiteEnvironment env =
      m_hasCustomEnv ? m_env : SuiteEnvironment::live();
  m_catalog = buildCatalog(env, m_favorites, m_recent);
  rebuildResults();
}

void CommandPalette::rebuildResults() {
  m_results = filterCatalog(m_catalog, m_query, m_categoryFilter);
  if (m_results.isEmpty())
    m_selectedIndex = 0;
  else
    m_selectedIndex = qBound(0, m_selectedIndex, int(m_results.size()) - 1);
  emit changed();
  emit selectionChanged();
}

void CommandPalette::setQuery(const QString &query) {
  if (m_query == query)
    return;
  m_query = query;
  m_selectedIndex = 0;
  rebuildResults();
}

void CommandPalette::setCategoryFilter(const QString &category) {
  static const QStringList allowed{"all",      "clipboard-text",
                                   "files",    "windows",
                                   "input",    "displays",
                                   "system-settings"};
  if (!allowed.contains(category) || m_categoryFilter == category)
    return;
  m_categoryFilter = category;
  m_selectedIndex = 0;
  rebuildResults();
}

void CommandPalette::setSelectedIndex(int index) {
  const int bounded =
      m_results.isEmpty() ? 0 : qBound(0, index, int(m_results.size()) - 1);
  if (m_selectedIndex == bounded)
    return;
  m_selectedIndex = bounded;
  emit selectionChanged();
}

void CommandPalette::moveSelection(int delta) {
  if (m_results.isEmpty())
    return;
  setSelectedIndex(m_selectedIndex + delta);
}

void CommandPalette::recordRecent(const QString &id) {
  if (id.isEmpty() || id.startsWith("instant:"))
    return;
  m_recent.removeAll(id);
  m_recent.prepend(id);
  while (m_recent.size() > 25)
    m_recent.removeLast();
  saveStore();
}

bool CommandPalette::activateSelected() {
  return activateIndex(m_selectedIndex);
}

bool CommandPalette::activateIndex(int index) {
  if (index < 0 || index >= m_results.size())
    return false;
  const auto item = m_results[index].toMap();
  const QString kind = item["kind"].toString();
  const QString id = item["id"].toString();

  if (kind == "copy-text") {
    const QString value = item["copyValue"].toString();
    QGuiApplication::clipboard()->setText(value);
    m_message = tr("Copied %1 to the clipboard.").arg(value);
    emit messageChanged();
    return true;
  }

  if (!item["executablesAvailable"].toBool()) {
    m_message =
        tr("Cannot run %1 — required provider executable is missing.")
            .arg(item["title"].toString());
    emit messageChanged();
    return false;
  }

  if (kind == "tool-window") {
    const QString toolId = item["toolId"].toString();
    recordRecent(id);
    if (receivers(SIGNAL(toolWindowRequested(QString))) > 0) {
      emit toolWindowRequested(toolId);
      m_message = tr("Opened %1.").arg(item["title"].toString());
      emit messageChanged();
      refresh();
      return true;
    }
  }

  const QString prog = item["program"].toString();
  const QStringList args = item["arguments"].toStringList();
  if (!m_launcher(prog, args)) {
    m_message = tr("Could not start %1.").arg(item["title"].toString());
    emit messageChanged();
    return false;
  }
  recordRecent(id);
  m_message = tr("Started %1.").arg(item["title"].toString());
  emit messageChanged();
  refresh();
  return true;
}

void CommandPalette::toggleFavoriteSelected() {
  if (m_selectedIndex < 0 || m_selectedIndex >= m_results.size())
    return;
  toggleFavoriteId(m_results[m_selectedIndex].toMap()["id"].toString());
}

void CommandPalette::toggleFavoriteId(const QString &id) {
  if (id.isEmpty() || id.startsWith("instant:"))
    return;
  if (m_favorites.contains(id)) {
    m_favorites.removeAll(id);
    m_message = tr("Removed from favorites.");
  } else {
    m_favorites.append(id);
    m_message = tr("Pinned to favorites.");
  }
  if (!saveStore())
    m_message = tr("Could not save command palette favorites.");
  emit messageChanged();
  const SuiteEnvironment env =
      m_hasCustomEnv ? m_env : SuiteEnvironment::live();
  m_catalog = buildCatalog(env, m_favorites, m_recent);
  rebuildResults();
}
