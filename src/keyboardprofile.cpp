#include "keyboardprofile.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QRegularExpression>
#include <QStringDecoder>

QStringList KeyboardProfile::keys() {
  return {"kb_layout", "kb_variant",  "kb_options",  "kb_model",
          "kb_rules",  "repeat_rate", "repeat_delay"};
}
QString KeyboardProfile::validate(const QVariantMap &s) {
  auto expected = keys();
  expected.sort();
  if (s.keys() != expected)
    return QObject::tr("Invalid keyboard profile fields.");
  for (const auto &key : keys()) {
    const auto v = s[key];
    if (key.startsWith("repeat_")) {
      const int low = key == "repeat_rate" ? 1 : 100,
                high = key == "repeat_rate" ? 100 : 2000;
      if (v.metaType().id() == QMetaType::QString ||
          v.metaType().id() == QMetaType::Bool || v.toDouble() != v.toInt() ||
          v.toInt() < low || v.toInt() > high)
        return QObject::tr(
            "Keyboard repeat rate must be 1–100 and delay 100–2000 ms.");
    } else if (v.metaType().id() != QMetaType::QString ||
               v.toString().size() > 512 ||
               !QRegularExpression("^[A-Za-z0-9_,:.-]*\\z")
                    .match(v.toString())
                    .hasMatch())
      return QObject::tr(
          "Keyboard identifiers may contain only letters, digits, commas, "
          "colons, dots, underscores and hyphens.");
  }
  const auto layouts = s["kb_layout"].toString().split(',');
  if (layouts.isEmpty() || layouts.size() > 4 || layouts.contains(QString()) ||
      s["kb_variant"].toString().split(',').size() > layouts.size())
    return QObject::tr(
        "Choose one to four layouts and no more variants than layouts.");
  return {};
}
QString KeyboardProfile::lua(const QVariantMap &s) {
  if (!validate(s).isEmpty())
    return {};
  QStringList values;
  for (const auto &key : keys())
    values << key + "=" +
                  (key.startsWith("repeat_") ? QString::number(s[key].toInt())
                                             : '"' + s[key].toString() + '"');
  return "hl.config({input={" + values.join(',') + "}})";
}
QByteArray KeyboardProfile::merge(const QByteArray &original,
                                  const QVariantMap &settings, QString &error) {
  error = validate(settings);
  if (!error.isEmpty())
    return {};
  QStringDecoder decoder(QStringDecoder::Utf8);
  decoder(original);
  if (original.size() > 262144 || decoder.hasError() ||
      original.contains('\0')) {
    error = QObject::tr("input.lua must be UTF-8 text, up to 256 KiB.");
    return {};
  }
  const QByteArray begin = "-- BEGIN WESTFARTHING WREN\n",
                   end = "-- END WESTFARTHING WREN\n";
  const int start = original.indexOf(begin), stop = original.indexOf(end);
  if (original.count("-- BEGIN WESTFARTHING WREN") != original.count(begin) ||
      original.count("-- END WESTFARTHING WREN") != original.count(end) ||
      (start < 0) != (stop < 0) ||
      (start >= 0 && (stop < start || original.indexOf(begin, start + 1) >= 0 ||
                      original.indexOf(end, stop + 1) >= 0 ||
                      (start > 0 && original[start - 1] != '\n')))) {
    error = QObject::tr(
        "The Wren configuration markers are damaged or duplicated.");
    return {};
  }
  const auto block = begin + lua(settings).toUtf8() + '\n' + end;
  const QByteArray result =
      start >= 0
          ? original.left(start) + block + original.mid(stop + end.size())
          : original +
                (original.isEmpty() || original.endsWith('\n')
                     ? QByteArray()
                     : QByteArray("\n")) +
                block;
  if (result.size() > 262144) {
    error = QObject::tr("input.lua must be UTF-8 text, up to 256 KiB.");
    return {};
  }
  return result;
}
QVariantMap
KeyboardProfile::inspect(const WorkspaceProfiles::Runner &runner,
                         const std::shared_ptr<std::atomic_bool> &cancel) {
  QVariantMap settings;
  for (const auto &key : keys()) {
    const auto r =
        runner("hyprctl", {"-j", "getoption", "input:" + key}, cancel);
    const auto object = QJsonDocument::fromJson(r.output).object();
    const auto field = key.startsWith("repeat_") ? "int" : "str";
    if (!r.ok || !object.contains(field))
      return {
          {"error", QObject::tr("Cannot read the active keyboard settings.")}};
    settings[key] = object[field].toVariant();
  }
  const auto error = validate(settings);
  if (!error.isEmpty())
    return {{"error", error}};
  return settings;
}
QString
KeyboardProfile::compile(const QVariantMap &s,
                         const WorkspaceProfiles::Runner &runner,
                         const std::shared_ptr<std::atomic_bool> &cancel) {
  auto error = validate(s);
  if (!error.isEmpty())
    return error;
  auto r = runner(
      "xkbcli",
      {"compile-keymap", "--test", "--layout", s["kb_layout"].toString(),
       "--variant", s["kb_variant"].toString(), "--options",
       s["kb_options"].toString(), "--model",
       s["kb_model"].toString().isEmpty() ? "pc105" : s["kb_model"].toString(),
       "--rules",
       s["kb_rules"].toString().isEmpty() ? "evdev" : s["kb_rules"].toString()},
      cancel);
  // xkbcommon can report an ignored option as an error while returning success.
  if (!r.ok || !r.output.trimmed().isEmpty() ||
      !r.diagnostics.trimmed().isEmpty())
    return QObject::tr("Keyboard validation failed. Check xkbcli and the "
                       "layout, variant and option identifiers: %1")
        .arg(QString::fromUtf8(r.output + r.diagnostics).left(1000));
  return {};
}
