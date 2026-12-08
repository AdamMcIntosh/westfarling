#include "keyboardmanager.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <QUuid>

namespace {
QVariantMap failure(const QString &text) { return {{"error", text}}; }
QByteArray read(const QString &path, bool *ok = nullptr,
                qint64 limit = 262144) {
  QFile file(path);
  bool success = !QFileInfo(path).isSymLink() && QFileInfo(path).isFile() &&
                 file.open(QIODevice::ReadOnly);
  auto bytes = success ? file.read(limit + 1) : QByteArray();
  success = success && bytes.size() <= limit;
  if (ok)
    *ok = success;
  return success ? bytes : QByteArray();
}
bool write(const QString &path, const QByteArray &bytes) {
  if (QFileInfo(path).isSymLink())
    return false;
  QSaveFile file(path);
  file.setDirectWriteFallback(false);
  return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() &&
         file.commit();
}
QString digest(const QByteArray &bytes) {
  return QString::fromLatin1(
      QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}
QByteArray json(const QVariantMap &m) {
  return QJsonDocument(QJsonObject::fromVariantMap(m)).toJson();
}
QVariantMap object(const QByteArray &bytes) {
  return QJsonDocument::fromJson(bytes).object().toVariantMap();
}
QByteArray decode(const QVariant &v) {
  return QByteArray::fromBase64(v.toString().toLatin1());
}
QVariantMap runtime(const KeyboardManager::Runner &runner,
                    const QVariantMap &settings,
                    const std::shared_ptr<std::atomic_bool> &cancel) {
  const auto code = KeyboardProfile::lua(settings);
  if (code.isEmpty() || !runner("hyprctl", {"eval", code}, cancel).ok)
    return failure(
        QObject::tr("Could not apply the temporary keyboard settings."));
  const auto actual = KeyboardProfile::inspect(runner, cancel);
  if (actual != settings)
    return failure(QObject::tr("The keyboard settings could not be verified."));
  return {};
}
} // namespace
KeyboardManager::KeyboardManager(QObject *parent)
    : KeyboardManager({QStandardPaths::writableLocation(
                           QStandardPaths::GenericDataLocation) +
                           "/westfarthing/wren",
                       QStandardPaths::writableLocation(
                           QStandardPaths::GenericConfigLocation) +
                           "/hypr/input.lua"},
                      WorkspaceProfiles::run, parent) {}
KeyboardManager::KeyboardManager(Paths paths, Runner runner, QObject *parent)
    : QObject(parent), m_paths(std::move(paths)), m_runner(std::move(runner)) {
  m_timer.setParent(this);
  m_timer.setObjectName("keyboardTrialTimer");
  m_timer.setSingleShot(true);
  m_timer.setInterval(30000);
  connect(&m_timer, &QTimer::timeout, this, &KeyboardManager::revert);
  listProfiles();
}
void KeyboardManager::work(
    std::function<QVariantMap(const std::shared_ptr<std::atomic_bool> &)> job,
    std::function<void(const QVariantMap &)> finish) {
  if (m_busy)
    return;
  m_busy = true;
  emit changed();
  auto result = std::make_shared<QVariantMap>();
  auto locker = std::make_shared<QEventLoopLocker>();
  auto *thread = QThread::create([job, result, locker] {
    *result = job(std::make_shared<std::atomic_bool>(false));
  });
  connect(thread, &QThread::finished, this,
          [this, thread, result, locker, finish] {
            m_busy = false;
            finish(*result);
            emit changed();
            thread->deleteLater();
          });
  thread->start();
}
void KeyboardManager::listProfiles() {
  m_profiles.clear();
  const auto files =
      QDir(m_paths.store)
          .entryList({"profile-*.json"}, QDir::Files, QDir::Time);
  for (const auto &file : files.mid(0, 100)) {
    const auto p = object(read(m_paths.store + '/' + file));
    if (!p["name"].toString().isEmpty() &&
        KeyboardProfile::validate(p["settings"].toMap()).isEmpty())
      m_profiles << QVariantMap{{"file", file}, {"name", p["name"]}};
  }
  const auto backup =
      object(read(m_paths.store + "/previous.json", nullptr, 1048576));
  m_canRestore = backup.contains("afterHash") &&
                 KeyboardProfile::validate(backup["before"].toMap()).isEmpty();
}
void KeyboardManager::refresh() {
  if (m_busy || m_trial)
    return;
  m_plan.clear();
  m_review.clear();
  work(
      [runner = m_runner](const auto &cancel) {
        return KeyboardProfile::inspect(runner, cancel);
      },
      [this](const auto &r) {
        m_message = r["error"].toString();
        if (m_message.isEmpty()) {
          m_settings = r;
          m_baseline = r;
        }
        listProfiles();
      });
}
void KeyboardManager::set(const QString &key, const QVariant &value) {
  if (m_busy || m_trial || !KeyboardProfile::keys().contains(key))
    return;
  m_settings[key] = value;
  m_plan.clear();
  m_review.clear();
  emit changed();
}
void KeyboardManager::capsMode(int mode) {
  if (m_busy || m_trial || mode < 1 || mode > 4)
    return;
  auto options =
      m_settings["kb_options"].toString().split(',', Qt::SkipEmptyParts);
  for (int i = options.size() - 1; i >= 0; --i)
    if (options[i].startsWith("caps:") || options[i] == "ctrl:nocaps" ||
        options[i] == "ctrl:swapcaps" ||
        options[i] == "omarchy:shift_caps_compose")
      options.removeAt(i);
  const QStringList choice{"", "", "caps:escape", "ctrl:nocaps",
                           "ctrl:swapcaps"};
  if (!choice[mode].isEmpty())
    options << choice[mode];
  set("kb_options", options.join(','));
}
void KeyboardManager::save(const QString &name) {
  if (m_busy || m_trial)
    return;
  m_message = KeyboardProfile::validate(m_settings);
  if (m_message.isEmpty() &&
      (name.trimmed().isEmpty() || name.size() > 80 || name.contains('\n')))
    m_message = tr("Choose a keyboard profile name of up to 80 characters.");
  if (m_message.isEmpty()) {
    if (!QDir().mkpath(m_paths.store) ||
        !write(m_paths.store + "/profile-" +
                   QUuid::createUuid().toString(QUuid::Id128) + ".json",
               json({{"name", name.trimmed()}, {"settings", m_settings}})))
      m_message = tr("Cannot save the keyboard profile.");
    else {
      m_message = tr("Keyboard profile saved as a new copy.");
      m_baseline = m_settings;
    }
  }
  listProfiles();
  emit changed();
}
void KeyboardManager::load(const QString &file) {
  if (m_busy || m_trial || !file.startsWith("profile-") || file.contains('/') ||
      file.contains('\\'))
    return;
  const auto p = object(read(m_paths.store + '/' + file));
  m_message = KeyboardProfile::validate(p["settings"].toMap());
  if (m_message.isEmpty()) {
    m_settings = p["settings"].toMap();
    m_baseline = m_settings;
    m_plan.clear();
    m_review.clear();
  }
  emit changed();
}
void KeyboardManager::preview() { prepare(false); }
void KeyboardManager::previewRestore() { prepare(true); }
void KeyboardManager::prepare(bool restore) {
  if (m_busy || m_trial)
    return;
  m_plan.clear();
  m_review.clear();
  work(
      [paths = m_paths, runner = m_runner, settings = m_settings,
       restore](const auto &cancel) {
        bool ok;
        const auto bytes = read(paths.input, &ok);
        if (!ok)
          return failure(tr("Wren requires a regular, readable input.lua file "
                            "up to 256 KiB."));
        const auto configErrors = runner("hyprctl", {"configerrors"}, cancel);
        if (!configErrors.ok || !configErrors.output.trimmed().isEmpty())
          return failure(tr("Resolve existing Hyprland configuration errors "
                            "before testing keyboard settings."));
        const auto before = KeyboardProfile::inspect(runner, cancel);
        if (before.contains("error"))
          return before;
        auto after = settings;
        QByteArray proposed;
        QString error;
        if (restore) {
          const auto backup =
              object(read(paths.store + "/previous.json", nullptr, 1048576));
          if (backup["afterHash"].toString() != digest(bytes))
            return failure(tr("input.lua changed since the saved keyboard "
                              "change. Restore is unavailable."));
          after = backup["before"].toMap();
          proposed = decode(backup["fileBefore"]);
        } else
          proposed = KeyboardProfile::merge(bytes, after, error);
        if (!error.isEmpty())
          return failure(error);
        error = KeyboardProfile::compile(after, runner, cancel);
        if (!error.isEmpty())
          return failure(error);
        QStringList changes;
        for (const auto &key : KeyboardProfile::keys())
          if (before[key] != after[key])
            changes << tr("%1: %2 → %3")
                           .arg(key, before[key].toString(),
                                after[key].toString());
        if (changes.isEmpty() && proposed == bytes)
          return failure(tr("The keyboard already matches this profile."));
        return QVariantMap{
            {"before", before},
            {"after", after},
            {"fileBefore", QString::fromLatin1(bytes.toBase64())},
            {"fileAfter", QString::fromLatin1(proposed.toBase64())},
            {"beforeHash", digest(bytes)},
            {"review", changes.join('\n') + "\n\n" +
                           tr("Test these settings for 30 seconds. Keep makes "
                              "them permanent in input.lua; Revert or timeout "
                              "restores the previous runtime settings.")}};
      },
      [this](const auto &r) {
        m_message = r["error"].toString();
        if (m_message.isEmpty()) {
          m_plan = r;
          m_review = r["review"].toString();
          emit reviewReady();
        }
      });
}
void KeyboardManager::test() {
  if (m_busy || m_trial || m_plan.isEmpty())
    return;
  if (!QDir().mkpath(m_paths.store)) {
    m_message = tr("Cannot create keyboard recovery storage.");
    emit changed();
    return;
  }
  m_trialLock = std::make_shared<QLockFile>(m_paths.store + "/.trial.lock");
  if (!m_trialLock->tryLock()) {
    m_trialLock.reset();
    m_message = tr("Another keyboard test is in progress.");
    emit changed();
    return;
  }
  const auto plan = m_plan;
  work(
      [paths = m_paths, runner = m_runner, plan](const auto &cancel) {
        bool ok;
        const auto bytes = read(paths.input, &ok);
        if (!ok || digest(bytes) != plan["beforeHash"] ||
            KeyboardProfile::inspect(runner, cancel) != plan["before"].toMap())
          return failure(
              tr("Keyboard settings changed after review. Review again."));
        auto result = runtime(runner, plan["after"].toMap(), cancel);
        if (result.contains("error")) {
          auto recovery = runtime(runner, plan["before"].toMap(), cancel);
          if (recovery.contains("error"))
            result["error"] = tr(
                "Temporary keyboard settings failed and automatic recovery "
                "failed. Reload Hyprland to restore the saved configuration.");
        }
        return result;
      },
      [this](const auto &r) {
        m_message = r["error"].toString();
        if (!m_message.isEmpty())
          m_trialLock.reset();
        if (m_message.isEmpty()) {
          m_trial = true;
          m_trialLocker = std::make_shared<QEventLoopLocker>();
          m_timer.start(30000);
          m_message = tr("Testing keyboard settings for 30 seconds. Choose "
                         "Keep or Revert.");
        }
      });
}
void KeyboardManager::revert() {
  if (m_busy) {
    if (m_trial)
      m_timer.start(1000);
    return;
  }
  if (!m_trial)
    return;
  m_timer.stop();
  const auto plan = m_plan;
  work(
      [runner = m_runner, plan](const auto &cancel) {
        const auto current = KeyboardProfile::inspect(runner, cancel);
        if (current != plan["after"].toMap())
          return failure(
              tr("Keyboard settings changed outside Wren. They were left "
                 "unchanged; reload Hyprland to use the saved configuration."));
        return runtime(runner, plan["before"].toMap(), cancel);
      },
      [this](const auto &r) {
        m_trial = false;
        m_trialLocker.reset();
        m_trialLock.reset();
        m_message =
            r.value("error", tr("Previous runtime keyboard settings restored."))
                .toString();
        m_plan.clear();
        m_review.clear();
      });
}
void KeyboardManager::keep() {
  if (m_busy || !m_trial)
    return;
  m_timer.stop();
  const auto plan = m_plan;
  work(
      [paths = m_paths, runner = m_runner, plan](const auto &cancel) {
        if (!QDir().mkpath(paths.store))
          return failure(tr("Cannot create keyboard recovery storage."));
        QLockFile lock(paths.store + "/.apply.lock");
        if (!lock.tryLock())
          return failure(tr("Another keyboard save is in progress."));
        bool ok;
        const auto bytes = read(paths.input, &ok);
        if (!ok || digest(bytes) != plan["beforeHash"] ||
            KeyboardProfile::inspect(runner, cancel) != plan["after"].toMap())
          return failure(tr("Keyboard settings changed during the test. Revert "
                            "and review again."));
        const auto proposed = decode(plan["fileAfter"]);
        auto backup = plan;
        backup["afterHash"] = digest(proposed);
        if (!write(paths.store + "/previous.json", json(backup)) ||
            !write(paths.input, proposed))
          return failure(
              tr("Cannot save keyboard configuration and recovery data."));
        auto reload = runner("hyprctl", {"reload"}, cancel);
        const auto errors = runner("hyprctl", {"configerrors"}, cancel);
        const auto actual = KeyboardProfile::inspect(runner, cancel);
        if (!reload.ok || !errors.ok || !errors.output.trimmed().isEmpty() ||
            actual != plan["after"].toMap()) {
          bool restored = false;
          if (digest(read(paths.input)) == digest(proposed) &&
              write(paths.input, bytes)) {
            const auto undo = runner("hyprctl", {"reload"}, cancel);
            restored =
                undo.ok &&
                runtime(runner, plan["before"].toMap(), cancel).isEmpty();
          }
          return QVariantMap{
              {"finished", true},
              {"error",
               restored
                   ? tr("Keyboard configuration failed verification; the "
                        "original file and runtime settings were restored.")
                   : tr("Keyboard save failed and recovery was incomplete. Use "
                        "the saved recovery record before further changes.")}};
        }
        return QVariantMap{
            {"finished", true},
            {"message", tr("Keyboard settings saved and verified.")}};
      },
      [this](const auto &r) {
        m_message = r.value("error", r.value("message")).toString();
        if (r["finished"].toBool()) {
          if (!r.contains("error")) {
            m_settings = m_plan["after"].toMap();
            m_baseline = m_settings;
          }
          m_trial = false;
          m_trialLocker.reset();
          m_trialLock.reset();
          m_plan.clear();
          m_review.clear();
        } else
          m_timer.start(1000);
        listProfiles();
      });
}
