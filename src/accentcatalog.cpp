#include "accentcatalog.h"
#include <QFile>
#include <QObject>
#include <QRegularExpression>
#include <QSet>

namespace {
QString keyLabel(const QString &name) {
  static const QMap<QString, QString> names{
      {"apostrophe", "'"}, {"quotedbl", "\""},  {"asciicircum", "^"},
      {"asciitilde", "~"}, {"grave", "`"},      {"minus", "-"},
      {"underscore", "_"}, {"comma", ","},      {"period", "."},
      {"slash", "/"},      {"backslash", "\\"}, {"less", "<"},
      {"greater", ">"},    {"equal", "="},      {"plus", "+"},
      {"colon", ":"},      {"semicolon", ";"},  {"parenleft", "("},
      {"parenright", ")"}, {"space", "Space"}};
  if (name.size() == 1 && name[0].isLetterOrNumber())
    return name;
  return names.value(name);
}
QMap<QString, QString> composeHints(const QString &path) {
  QMap<QString, QString> hints;
  if (path.isEmpty())
    return hints;
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly))
    return hints;
  const auto bytes = file.read(2097153);
  if (bytes.size() > 2097152)
    return hints;
  const QRegularExpression line(
      "^<Multi_key>((?:\\s+<[A-Za-z0-9_]+>){2,3})\\s*:\\s*\"([^\"\\\\]+)\"");
  const QRegularExpression token("<([A-Za-z0-9_]+)>");
  for (const auto &text : QString::fromUtf8(bytes).split('\n')) {
    const auto match = line.match(text);
    if (!match.hasMatch() || match.captured(2).size() != 1)
      continue;
    QStringList keys;
    auto tokens = token.globalMatch(match.captured(1));
    bool valid = true;
    while (tokens.hasNext()) {
      const auto name = keyLabel(tokens.next().captured(1));
      if (name.isEmpty()) {
        valid = false;
        break;
      }
      keys << name;
    }
    const auto character = match.captured(2);
    if (valid && !hints.contains(character))
      hints[character] = keys.join(" → ");
  }
  return hints;
}
} // namespace
QVariantList AccentCatalog::entries(const QString &composeFile) {
  struct Mark {
    ushort code;
    QString name, keyword;
  };
  const QList<Mark> marks{
      {0x301, QObject::tr("Acute accent"), "acute"},
      {0x300, QObject::tr("Grave accent"), "grave"},
      {0x302, QObject::tr("Circumflex"), "circumflex"},
      {0x303, QObject::tr("Tilde"), "tilde"},
      {0x308, QObject::tr("Diaeresis / umlaut"), "diaeresis umlaut"},
      {0x30A, QObject::tr("Ring above"), "ring"},
      {0x327, QObject::tr("Cedilla"), "cedilla"},
      {0x30C, QObject::tr("Caron"), "caron hacek"},
      {0x304, QObject::tr("Macron"), "macron"},
      {0x306, QObject::tr("Breve"), "breve"},
      {0x328, QObject::tr("Ogonek"), "ogonek"},
      {0x307, QObject::tr("Dot above"), "dot above"},
      {0x323, QObject::tr("Dot below"), "dot below"},
      {0x30B, QObject::tr("Double acute"), "double acute"},
      {0x326, QObject::tr("Comma below"), "comma below"},
      {0x31B, QObject::tr("Horn"), "horn"}};
  QVariantList result;
  QSet<QString> seen;
  const auto hints = composeHints(composeFile);
  auto add = [&](const QString &character, const QString &base,
                 const QString &name, const QString &keywords) {
    if (character.size() != 1 || seen.contains(character))
      return;
    seen.insert(character);
    result << QVariantMap{
        {"character", character},
        {"base", base.toLower()},
        {"name", name},
        {"keywords", keywords},
        {"codepoint", QString("U+%1")
                          .arg(uint(character[0].unicode()), 4, 16, QChar('0'))
                          .toUpper()},
        {"compose", hints.value(character)}};
  };
  for (char base = 'a'; base <= 'z'; ++base) {
    for (bool upper : {false, true}) {
      const QString letter =
          upper ? QString(QChar(base)).toUpper() : QString(QChar(base));
      for (const auto &mark : marks) {
        const auto composed = (letter + QChar(mark.code))
                                  .normalized(QString::NormalizationForm_C);
        if (composed.size() == 1 && composed != letter)
          add(composed, letter, QObject::tr("%1 — %2").arg(letter, mark.name),
              QString(base) + ' ' + mark.keyword);
      }
    }
  }
  struct Extra {
    const char *lower, *upper, *base;
    QString name;
    const char *keyword;
  };
  const QList<Extra> extras{
      {"æ", "Æ", "a", QObject::tr("AE ligature"), "ae ligature"},
      {"œ", "Œ", "o", QObject::tr("OE ligature"), "oe ligature"},
      {"ø", "Ø", "o", QObject::tr("O with stroke"), "stroke slash"},
      {"ł", "Ł", "l", QObject::tr("L with stroke"), "stroke slash"},
      {"đ", "Đ", "d", QObject::tr("D with stroke"), "stroke slash"},
      {"ð", "Ð", "d", QObject::tr("Eth"), "eth"},
      {"þ", "Þ", "t", QObject::tr("Thorn"), "thorn"},
      {"ß", "ẞ", "s", QObject::tr("Sharp S"), "sharp s eszett"},
      {"ı", "", "i", QObject::tr("Dotless I"), "dotless"},
      {"ŋ", "Ŋ", "n", QObject::tr("Eng"), "eng"},
      {"ħ", "Ħ", "h", QObject::tr("H with stroke"), "stroke slash"}};
  for (const auto &extra : extras)
    for (const auto *s : {extra.lower, extra.upper})
      if (*s)
        add(QString::fromUtf8(s), extra.base, extra.name, extra.keyword);
  return result;
}
QVariantList AccentCatalog::search(const QVariantList &entries,
                                   const QString &query) {
  const auto q =
      query.trimmed().normalized(QString::NormalizationForm_C).toCaseFolded();
  QVariantList result;
  const bool baseOnly =
      q.size() == 1 && q[0] >= QChar('a') && q[0] <= QChar('z');
  for (const auto &v : entries) {
    const auto row = v.toMap();
    if (q.isEmpty() ||
        (baseOnly
             ? row["base"].toString() == q
             : row["character"].toString().toCaseFolded() == q ||
                   row["codepoint"].toString().toCaseFolded().contains(q) ||
                   row["name"].toString().toCaseFolded().contains(q) ||
                   row["keywords"].toString().contains(q)))
      result << row;
  }
  return result;
}
bool AccentCatalog::contains(const QString &character) {
  static const auto rows = entries(QString());
  for (const auto &v : rows)
    if (v.toMap()["character"] == character)
      return true;
  return false;
}
