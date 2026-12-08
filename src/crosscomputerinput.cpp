#include "crosscomputerinput.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
const QStringList &validPositions() {
  static const QStringList positions{"left", "right", "top", "bottom"};
  return positions;
}

QString sanitizeInlineText(const QString &raw, int maxLen = 64) {
  QString out;
  out.reserve(qMin(int(raw.size()), maxLen));
  for (const QChar c : raw) {
    if (out.size() >= maxLen)
      break;
    if (c.isPrint() && c != '\r' && c != '\n' && c != '\t')
      out.append(c);
  }
  return out.trimmed();
}

QString tomlEscapeString(const QString &s) {
  QString out;
  out.reserve(s.size() + 4);
  for (const QChar c : s) {
    if (c == '\\')
      out += "\\\\";
    else if (c == '"')
      out += "\\\"";
    else if (c.isPrint())
      out += c;
  }
  return out;
}
} // namespace

QString CrossComputerInput::defaultConfigPath() {
  return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) +
         "/albatross.json";
}

QString CrossComputerInput::defaultRuntimeTomlPath() {
  QString stateDir =
      QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
  if (stateDir.isEmpty())
    stateDir = QDir::homePath() + "/.local/state";
  return stateDir + "/westfarthing/albatross-lan-mouse.toml";
}

QString CrossComputerInput::normalizeFingerprint(const QString &input,
                                                 bool *ok) {
  QString hexOnly;
  hexOnly.reserve(64);
  const QString trimmed = input.trimmed();
  for (const QChar c : trimmed) {
    if (c == ':' || c == '-' || c.isSpace())
      continue;
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
        (c >= 'A' && c <= 'F')) {
      hexOnly.append(c.toLower());
    } else {
      if (ok)
        *ok = false;
      return {};
    }
  }
  if (hexOnly.isEmpty()) {
    if (ok)
      *ok = true;
    return {};
  }
  if (hexOnly.size() != 64) {
    if (ok)
      *ok = false;
    return {};
  }
  QStringList pairs;
  pairs.reserve(32);
  for (int i = 0; i < 64; i += 2)
    pairs.append(hexOnly.mid(i, 2));
  if (ok)
    *ok = true;
  return pairs.join(':');
}

bool CrossComputerInput::validHostOrIp(const QString &value) {
  const QString trimmed = value.trimmed();
  if (trimmed.isEmpty() || trimmed.size() > 253)
    return false;
  QHostAddress addr;
  if (addr.setAddress(trimmed))
    return true;
  static const QRegularExpression hostRe(
      QStringLiteral("^[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?"
                     "(?:\\.[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?)*$"));
  return hostRe.match(trimmed).hasMatch();
}

QString CrossComputerInput::releaseChordForPreset(int preset) {
  if (preset == 1)
    return QStringLiteral("KeyLeftCtrl, KeyLeftShift, KeyEscape");
  if (preset == 2)
    return QStringLiteral("KeyRightCtrl, KeyRightShift, KeyQ");
  return QStringLiteral("KeyA, KeyS, KeyD, KeyF");
}

CrossComputerInput::CrossComputerInput(QObject *parent,
                                       const QString &configPath,
                                       const QString &runtimeTomlPath,
                                       ExecutableFinder finder,
                                       PathChecker pathChecker,
                                       EnvReader envReader)
    : QObject(parent),
      m_configPath(configPath.isEmpty() ? defaultConfigPath() : configPath),
      m_runtimeTomlPath(runtimeTomlPath.isEmpty() ? defaultRuntimeTomlPath()
                                                  : runtimeTomlPath),
      m_findExecutable(finder ? std::move(finder)
                              : [](const QString &prog) {
                                  return QStandardPaths::findExecutable(prog);
                                }),
      m_pathExists(pathChecker ? std::move(pathChecker)
                               : [](const QString &path) {
                                   return QFileInfo::exists(path);
                                 }),
      m_envVar(envReader ? std::move(envReader) : [](const QString &name) {
        return qEnvironmentVariable(name.toUtf8().constData());
      }) {
  m_stopTimer.setSingleShot(true);
  m_stopTimer.setInterval(1500);
  connect(&m_stopTimer, &QTimer::timeout, this, [this]() {
    if (m_process.state() != QProcess::NotRunning)
      m_process.kill();
  });

  connect(&m_process, &QProcess::started, this, [this]() {
    m_starting = false;
    m_running = true;
    emit sessionChanged();
    setMessage(tr("Cross-computer input sharing is active on UDP port %1.")
                   .arg(m_listenPort));
  });

  connect(&m_process, &QProcess::readyReadStandardOutput, this, [this]() {
    appendOutput(m_process.readAllStandardOutput());
  });
  connect(&m_process, &QProcess::readyReadStandardError, this, [this]() {
    appendOutput(m_process.readAllStandardError());
  });

  connect(&m_process, &QProcess::errorOccurred, this,
          [this](QProcess::ProcessError err) {
            if (m_stoppingIntentionally && err == QProcess::Crashed)
              return;
            m_stopTimer.stop();
            m_starting = false;
            m_running = false;
            emit sessionChanged();
            setMessage(tr("Input-sharing provider failed to run: %1")
                           .arg(m_process.errorString()));
          });

  connect(&m_process, &QProcess::finished, this,
          [this](int exitCode, QProcess::ExitStatus status) {
            m_stopTimer.stop();
            appendOutput(m_process.readAllStandardOutput());
            appendOutput(m_process.readAllStandardError());
            const bool intentional = m_stoppingIntentionally;
            const bool shouldReconnect = m_reconnectPending;
            m_stoppingIntentionally = false;
            m_reconnectPending = false;
            m_starting = false;
            m_running = false;
            emit sessionChanged();

            if (shouldReconnect) {
              startSession();
              return;
            }
            if (intentional) {
              setMessage(tr("Disconnected and stopped local input sharing."));
            } else if (status == QProcess::CrashExit || exitCode != 0) {
              setMessage(
                  tr("Input-sharing provider exited unexpectedly (code %1).")
                      .arg(exitCode));
            } else {
              setMessage(tr("Input-sharing session ended."));
            }
          });

  refreshEnvironment();
  reload();
}

CrossComputerInput::~CrossComputerInput() {
  m_stopTimer.stop();
  m_process.disconnect(this);
  if (m_process.state() != QProcess::NotRunning) {
    m_process.terminate();
    if (!m_process.waitForFinished(600)) {
      m_process.kill();
      m_process.waitForFinished(400);
    }
  }
}

void CrossComputerInput::setMessage(const QString &msg) {
  if (m_message == msg)
    return;
  m_message = msg;
  emit messageChanged();
}

void CrossComputerInput::setListenPort(int port) {
  const int bounded = qBound(1024, port, 65535);
  if (m_listenPort == bounded)
    return;
  m_listenPort = bounded;
  m_dirty = true;
  emit changed();
}

void CrossComputerInput::setReleasePreset(int preset) {
  const int bounded = qBound(0, preset, 2);
  if (m_releasePreset == bounded)
    return;
  m_releasePreset = bounded;
  m_dirty = true;
  emit changed();
}

void CrossComputerInput::setAllowUnverifiedPairing(bool allow) {
  if (m_allowUnverifiedPairing == allow)
    return;
  m_allowUnverifiedPairing = allow;
  emit changed();
}

void CrossComputerInput::refreshEnvironment() {
  m_providerPath = m_findExecutable("lan-mouse");
  m_alternateProviders.clear();
  for (const QString &alt :
       {QStringLiteral("deskflow"), QStringLiteral("input-leap")}) {
    if (!m_findExecutable(alt).isEmpty())
      m_alternateProviders.append(alt);
  }

  const QString runtime = m_envVar("XDG_RUNTIME_DIR");
  const QString waylandDisplay = m_envVar("WAYLAND_DISPLAY");
  m_waylandReady =
      !waylandDisplay.isEmpty() &&
      (QDir::isAbsolutePath(waylandDisplay)
           ? m_pathExists(waylandDisplay)
           : (!runtime.isEmpty() &&
              m_pathExists(runtime + "/" + waylandDisplay)));

  const QString hyprSig = m_envVar("HYPRLAND_INSTANCE_SIGNATURE");
  m_hyprlandReady =
      !hyprSig.isEmpty() &&
      ((!runtime.isEmpty() &&
        m_pathExists(runtime + "/hypr/" + hyprSig + "/.socket.sock")) ||
       m_pathExists("/tmp/hypr/" + hyprSig + "/.socket.sock"));

  m_inputCapturePortal = m_pathExists(
      QStringLiteral("/usr/share/xdg-desktop-portal/portals/hyprland.portal"));

  buildDiagnostics();
  emit environmentChanged();
}

void CrossComputerInput::retranslate() {
  buildDiagnostics();
  emit environmentChanged();
}

void CrossComputerInput::buildDiagnostics() {
  QVariantList list;
  list.append(QVariantMap{
      {"name", tr("lan-mouse provider")},
      {"status", providerAvailable() ? QStringLiteral("supported")
                                     : QStringLiteral("missing")},
      {"statusLabel", providerAvailable() ? tr("Installed") : tr("Missing")},
      {"detail",
       providerAvailable()
           ? tr("Found at %1. Supports Hyprland Wayland virtual input, layer-shell edge barriers, and encrypted DTLS LAN peers across Linux, macOS, and Windows.")
                 .arg(m_providerPath)
           : tr("Install lan-mouse from Arch extra (pacman -S lan-mouse) to enable live cross-computer mouse and keyboard sharing.")},
  });

  list.append(QVariantMap{
      {"name", tr("Wayland & Hyprland session")},
      {"status", (m_waylandReady && m_hyprlandReady)
                     ? QStringLiteral("supported")
                     : (m_waylandReady ? QStringLiteral("partial")
                                       : QStringLiteral("missing"))},
      {"statusLabel",
       (m_waylandReady && m_hyprlandReady)
           ? tr("Active")
           : (m_waylandReady ? tr("Wayland only") : tr("Inactive"))},
      {"detail",
       (m_waylandReady && m_hyprlandReady)
           ? tr("Hyprland provides zwlr_virtual_pointer_manager_v1, zwp_virtual_keyboard_v1, and wlr-layer-shell for both sending and receiving input.")
           : tr("Start Albatross inside an active Hyprland Wayland session before starting live input sharing.")},
  });

  list.append(QVariantMap{
      {"name", tr("Portal & alternate KVM backends")},
      {"status", m_inputCapturePortal ? QStringLiteral("partial")
                                      : QStringLiteral("missing")},
      {"statusLabel",
       m_alternateProviders.isEmpty()
           ? (m_inputCapturePortal ? tr("InputCapture ready")
                                   : tr("No portal file"))
           : tr("Also found: %1").arg(m_alternateProviders.join(", "))},
      {"detail",
       tr("xdg-desktop-portal-hyprland implements InputCapture but not RemoteDesktop, so portal-only receiver clients cannot inject input on Hyprland without wlroots virtual-input support.")},
  });

  m_diagnostics = list;
}

void CrossComputerInput::reload() {
  m_allowUnverifiedPairing = false;
  QFile file(m_configPath);
  if (!file.exists()) {
    m_listenPort = 4242;
    m_releasePreset = 0;
    m_peers.clear();
    m_dirty = false;
    emit changed();
    setMessage(providerAvailable()
                   ? tr("Add a peer computer and pin its SHA-256 DTLS fingerprint before starting.")
                   : tr("Configure peers now or install lan-mouse (pacman -S lan-mouse) to start live sharing."));
    return;
  }

  if (file.size() > MaxConfigBytes || !file.open(QIODevice::ReadOnly)) {
    setMessage(tr("Could not read saved Albatross profile."));
    return;
  }

  QJsonParseError parseErr;
  const auto doc = QJsonDocument::fromJson(file.readAll(), &parseErr);
  if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
    setMessage(tr("Saved Albatross profile has invalid JSON format."));
    return;
  }

  const QJsonObject root = doc.object();
  const int port = root["listenPort"].toInt(4242);
  m_listenPort = qBound(1024, port, 65535);
  m_releasePreset = qBound(0, root["releasePreset"].toInt(0), 2);

  QVariantList loadedPeers;
  const QJsonArray arr = root["peers"].toArray();
  for (int i = 0; i < arr.size() && loadedPeers.size() < MaxPeers; ++i) {
    if (!arr[i].isObject())
      continue;
    const QJsonObject o = arr[i].toObject();
    QString pos = o["position"].toString("right").trimmed().toLower();
    if (!validPositions().contains(pos))
      pos = QStringLiteral("right");
    bool fpOk = false;
    const QString normFp =
        normalizeFingerprint(o["fingerprint"].toString(), &fpOk);
    loadedPeers.append(QVariantMap{
        {"name", sanitizeInlineText(o["name"].toString(), 64)},
        {"position", pos},
        {"hostname", sanitizeInlineText(o["hostname"].toString(), 253)},
        {"ips", sanitizeInlineText(o["ips"].toString(), 256)},
        {"port", qBound(1024, o["port"].toInt(4242), 65535)},
        {"fingerprint", fpOk ? normFp : sanitizeInlineText(o["fingerprint"].toString(), 120)},
        {"enabled", o["enabled"].toBool(true)},
    });
  }

  m_peers = loadedPeers;
  m_dirty = false;
  emit changed();
  setMessage(tr("Loaded saved cross-computer input profile."));
}

bool CrossComputerInput::save() {
  QString err;
  if (!validateConfiguration(false, &err)) {
    setMessage(err);
    return false;
  }

  const QFileInfo info(m_configPath);
  if (!QDir().mkpath(info.absolutePath())) {
    setMessage(tr("Cannot create Albatross configuration folder."));
    return false;
  }

  QJsonArray peersArray;
  for (const QVariant &v : m_peers) {
    const QVariantMap p = v.toMap();
    bool fpOk = false;
    const QString fp = normalizeFingerprint(p["fingerprint"].toString(), &fpOk);
    peersArray.append(QJsonObject{
        {"name", sanitizeInlineText(p["name"].toString(), 64)},
        {"position", p["position"].toString()},
        {"hostname", p["hostname"].toString().trimmed()},
        {"ips", p["ips"].toString().trimmed()},
        {"port", p.value("port", 4242).toInt()},
        {"fingerprint", fpOk ? fp : QString()},
        {"enabled", p.value("enabled", true).toBool()},
    });
  }

  const QJsonObject root{
      {"version", 1},
      {"listenPort", m_listenPort},
      {"releasePreset", m_releasePreset},
      {"peers", peersArray},
  };

  const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
  if (payload.size() > MaxConfigBytes) {
    setMessage(tr("Albatross profile exceeds 64 KiB."));
    return false;
  }

  QSaveFile out(m_configPath);
  out.setDirectWriteFallback(false);
  if (!out.open(QIODevice::WriteOnly) || out.write(payload) != payload.size() ||
      !out.commit()) {
    setMessage(tr("Could not save Albatross profile."));
    return false;
  }
  QFile::setPermissions(m_configPath,
                        QFile::ReadOwner | QFile::WriteOwner);
  m_dirty = false;
  emit changed();
  setMessage(tr("Saved Albatross peer profile."));
  return true;
}

QString CrossComputerInput::nextAvailablePosition() const {
  QStringList used;
  for (const QVariant &v : m_peers)
    used.append(v.toMap()["position"].toString());
  for (const QString &pos : validPositions()) {
    if (!used.contains(pos))
      return pos;
  }
  return QStringLiteral("right");
}

void CrossComputerInput::addPeer() {
  if (m_peers.size() >= MaxPeers) {
    setMessage(tr("At most four directional peers (left, right, top, bottom) can be configured."));
    return;
  }
  const int number = m_peers.size() + 1;
  m_peers.append(QVariantMap{
      {"name", tr("Peer %1").arg(number)},
      {"position", nextAvailablePosition()},
      {"hostname", QString()},
      {"ips", QString()},
      {"port", 4242},
      {"fingerprint", QString()},
      {"enabled", true},
  });
  m_dirty = true;
  emit changed();
}

void CrossComputerInput::removePeer(int index) {
  if (index < 0 || index >= m_peers.size())
    return;
  m_peers.removeAt(index);
  m_dirty = true;
  emit changed();
}

void CrossComputerInput::setPeerField(int index, const QString &field,
                                      const QVariant &value) {
  if (index < 0 || index >= m_peers.size())
    return;
  QVariantMap peer = m_peers[index].toMap();
  if (field == "name") {
    peer["name"] = sanitizeInlineText(value.toString(), 64);
  } else if (field == "position") {
    const QString pos = value.toString().trimmed().toLower();
    if (!validPositions().contains(pos))
      return;
    peer["position"] = pos;
  } else if (field == "hostname") {
    peer["hostname"] = sanitizeInlineText(value.toString(), 253);
  } else if (field == "ips") {
    peer["ips"] = sanitizeInlineText(value.toString(), 256);
  } else if (field == "port") {
    peer["port"] = qBound(1024, value.toInt(), 65535);
  } else if (field == "fingerprint") {
    peer["fingerprint"] = sanitizeInlineText(value.toString(), 120);
  } else if (field == "enabled") {
    peer["enabled"] = value.toBool();
  } else {
    return;
  }
  if (m_peers[index].toMap() == peer)
    return;
  m_peers[index] = peer;
  m_dirty = true;
  emit changed();
}

void CrossComputerInput::pinFingerprint(int index, const QString &fingerprint) {
  if (index < 0 || index >= m_peers.size())
    return;
  bool ok = false;
  const QString norm = normalizeFingerprint(fingerprint, &ok);
  if (!ok || norm.isEmpty()) {
    setMessage(tr("Invalid SHA-256 certificate fingerprint."));
    return;
  }
  QVariantMap peer = m_peers[index].toMap();
  peer["fingerprint"] = norm;
  m_peers[index] = peer;
  m_allowUnverifiedPairing = false;
  m_dirty = true;
  emit changed();
  setMessage(tr("Pinned SHA-256 fingerprint for %1 and disabled unverified pairing.")
                 .arg(peer["name"].toString().isEmpty()
                          ? peer["hostname"].toString()
                          : peer["name"].toString()));
}

void CrossComputerInput::clearLogs() {
  if (m_logLines.isEmpty() && m_discoveredFingerprints.isEmpty())
    return;
  m_logLines.clear();
  m_discoveredFingerprints.clear();
  emit logChanged();
}

bool CrossComputerInput::validateConfiguration(bool requireActivePeer,
                                               QString *errorOut,
                                               QString *tomlOut) const {
  if (m_listenPort < 1024 || m_listenPort > 65535) {
    if (errorOut)
      *errorOut = tr("Listen port must be between 1024 and 65535.");
    return false;
  }
  if (m_peers.size() > MaxPeers) {
    if (errorOut)
      *errorOut = tr("At most four directional peers can be configured.");
    return false;
  }

  QStringList activeEdges;
  QStringList lines;
  lines << QStringLiteral("# Generated by Westfarthing Albatross — scoped runtime configuration");
  lines << QStringLiteral("port = %1").arg(m_listenPort);
  lines << QStringLiteral("release_bind = [%1]")
               .arg([&]() {
                 QStringList tokens;
                 for (const QString &part :
                      releaseChordForPreset(m_releasePreset).split(','))
                   tokens << QStringLiteral("\"%1\"").arg(part.trimmed());
                 return tokens.join(QStringLiteral(", "));
               }());

  QMap<QString, QString> authorizedFingerprints;
  int enabledCount = 0;

  for (int i = 0; i < m_peers.size(); ++i) {
    const QVariantMap peer = m_peers[i].toMap();
    const bool enabled = peer.value("enabled", true).toBool();
    const QString label = peer["name"].toString().trimmed().isEmpty()
                              ? tr("Peer %1").arg(i + 1)
                              : peer["name"].toString().trimmed();
    const QString pos = peer["position"].toString().trimmed().toLower();
    if (!validPositions().contains(pos)) {
      if (errorOut)
        *errorOut = tr("%1 has an invalid screen edge.").arg(label);
      return false;
    }

    const QString host = peer["hostname"].toString().trimmed();
    const QString ipsRaw = peer["ips"].toString().trimmed();
    QStringList validIps;
    if (!ipsRaw.isEmpty()) {
      const QStringList parts = ipsRaw.split(',', Qt::SkipEmptyParts);
      if (parts.size() > 8) {
        if (errorOut)
          *errorOut = tr("%1 lists more than eight IP addresses.").arg(label);
        return false;
      }
      for (const QString &part : parts) {
        const QString candidate = part.trimmed();
        QHostAddress addr;
        if (!addr.setAddress(candidate)) {
          if (errorOut)
            *errorOut =
                tr("%1 has an invalid IP address: %2").arg(label, candidate);
          return false;
        }
        validIps.append(candidate);
      }
    }

    if (!host.isEmpty() && !validHostOrIp(host)) {
      if (errorOut)
        *errorOut = tr("%1 has an invalid hostname or IP address.").arg(label);
      return false;
    }

    if (enabled && host.isEmpty() && validIps.isEmpty()) {
      if (errorOut)
        *errorOut =
            tr("%1 needs a valid hostname or IP address.").arg(label);
      return false;
    }

    const int peerPort = peer.value("port", 4242).toInt();
    if (peerPort < 1024 || peerPort > 65535) {
      if (errorOut)
        *errorOut =
            tr("%1 port must be between 1024 and 65535.").arg(label);
      return false;
    }

    bool fpOk = false;
    const QString normFp =
        normalizeFingerprint(peer["fingerprint"].toString(), &fpOk);
    if (!fpOk) {
      if (errorOut)
        *errorOut = tr("%1 has an invalid SHA-256 fingerprint (expected 64 hex digits).")
                        .arg(label);
      return false;
    }

    if (!enabled)
      continue;

    if (activeEdges.contains(pos)) {
      if (errorOut)
        *errorOut = tr("Two active peers cannot share the %1 screen edge.")
                        .arg(pos);
      return false;
    }
    activeEdges.append(pos);

    if (normFp.isEmpty() && !m_allowUnverifiedPairing) {
      if (errorOut)
        *errorOut = tr("%1 has no pinned SHA-256 fingerprint. Enter its certificate fingerprint or enable temporary pairing discovery.")
                        .arg(label);
      return false;
    }

    ++enabledCount;
    if (!normFp.isEmpty())
      authorizedFingerprints.insert(normFp, label);

    lines << QString();
    lines << QStringLiteral("[[clients]]");
    lines << QStringLiteral("position = \"%1\"").arg(pos);
    if (!host.isEmpty())
      lines << QStringLiteral("hostname = \"%1\"").arg(tomlEscapeString(host));
    if (!validIps.isEmpty()) {
      QStringList quotedIps;
      for (const QString &ip : validIps)
        quotedIps << QStringLiteral("\"%1\"").arg(ip);
      lines << QStringLiteral("ips = [%1]").arg(quotedIps.join(QStringLiteral(", ")));
    }
    lines << QStringLiteral("port = %1").arg(peerPort);
    lines << QStringLiteral("activate_on_startup = true");
  }

  if (requireActivePeer && enabledCount == 0) {
    if (errorOut)
      *errorOut = tr("Add and enable at least one peer computer before starting.");
    return false;
  }

  if (!authorizedFingerprints.isEmpty()) {
    lines << QString();
    lines << QStringLiteral("[authorized_fingerprints]");
    for (auto it = authorizedFingerprints.cbegin();
         it != authorizedFingerprints.cend(); ++it) {
      lines << QStringLiteral("\"%1\" = \"%2\"")
                   .arg(it.key(), tomlEscapeString(it.value()));
    }
  }

  if (tomlOut)
    *tomlOut = lines.join('\n') + '\n';
  return true;
}

QString CrossComputerInput::tomlPreview() const {
  QString err;
  QString toml;
  if (validateConfiguration(false, &err, &toml))
    return toml;
  return QStringLiteral("# ") + err;
}

bool CrossComputerInput::previewStart() {
  refreshEnvironment();
  if (!providerAvailable()) {
    setMessage(tr("Cannot start sharing: lan-mouse is not installed (pacman -S lan-mouse)."));
    return false;
  }
  if (!m_waylandReady) {
    setMessage(tr("Cannot start sharing outside an active Wayland session."));
    return false;
  }

  QString err;
  QString toml;
  if (!validateConfiguration(true, &err, &toml)) {
    setMessage(err);
    return false;
  }

  QStringList summary;
  summary << tr("Provider: %1").arg(m_providerPath);
  summary << tr("Local UDP listen port: %1").arg(m_listenPort);
  summary << tr("Emergency release shortcut: %1")
                 .arg(releaseChordForPreset(m_releasePreset));
  if (m_allowUnverifiedPairing) {
    summary << QString();
    summary << tr("WARNING — Unverified pairing mode is enabled for this session. Pin the peer's SHA-256 fingerprint once it appears in the session log, then disable unverified pairing.");
  }
  summary << QString();
  summary << toml.trimmed();

  m_review = summary.join('\n');
  emit reviewChanged();
  return true;
}

bool CrossComputerInput::startSession() {
  if (m_running || m_starting)
    return false;
  refreshEnvironment();
  if (!providerAvailable()) {
    setMessage(tr("Cannot start sharing: lan-mouse is not installed (pacman -S lan-mouse)."));
    return false;
  }
  if (!m_waylandReady) {
    setMessage(tr("Cannot start sharing outside an active Wayland session."));
    return false;
  }

  QString err;
  QString toml;
  if (!validateConfiguration(true, &err, &toml)) {
    setMessage(err);
    return false;
  }

  const QFileInfo runtimeInfo(m_runtimeTomlPath);
  if (!QDir().mkpath(runtimeInfo.absolutePath())) {
    setMessage(tr("Cannot create runtime state directory for Albatross."));
    return false;
  }

  const QByteArray bytes = toml.toUtf8();
  QSaveFile runtimeFile(m_runtimeTomlPath);
  runtimeFile.setDirectWriteFallback(false);
  if (!runtimeFile.open(QIODevice::WriteOnly) ||
      runtimeFile.write(bytes) != bytes.size() || !runtimeFile.commit()) {
    setMessage(tr("Cannot write runtime lan-mouse configuration."));
    return false;
  }
  QFile::setPermissions(m_runtimeTomlPath,
                        QFile::ReadOwner | QFile::WriteOwner);

  m_stoppingIntentionally = false;
  m_starting = true;
  emit sessionChanged();
  setMessage(tr("Starting lan-mouse daemon on UDP port %1…").arg(m_listenPort));
  m_process.start(m_providerPath,
                  {QStringLiteral("--daemon"), QStringLiteral("--config"),
                   m_runtimeTomlPath});
  return true;
}

void CrossComputerInput::stopSession() {
  if (m_process.state() == QProcess::NotRunning) {
    m_starting = false;
    m_running = false;
    emit sessionChanged();
    return;
  }
  m_stoppingIntentionally = true;
  m_process.terminate();
  m_stopTimer.start();
}

bool CrossComputerInput::reconnectSession() {
  QString err;
  if (!validateConfiguration(true, &err)) {
    setMessage(err);
    return false;
  }
  if (m_process.state() != QProcess::NotRunning) {
    m_reconnectPending = true;
    m_running = false;
    m_starting = true;
    emit sessionChanged();
    stopSession();
    return true;
  }
  return startSession();
}

void CrossComputerInput::appendOutput(const QByteArray &raw) {
  if (raw.isEmpty())
    return;
  const QString chunk = QString::fromUtf8(raw);
  static const QRegularExpression fpRe(
      QStringLiteral("((?:[0-9a-fA-F]{2}:){31}[0-9a-fA-F]{2})"));

  bool changedLog = false;
  const QStringList lines = chunk.split('\n', Qt::SkipEmptyParts);
  for (const QString &line : lines) {
    const QString clean = sanitizeInlineText(line, 240);
    if (clean.isEmpty())
      continue;
    m_logLines.append(clean);
    while (m_logLines.size() > MaxLogLines)
      m_logLines.removeFirst();
    changedLog = true;

    auto it = fpRe.globalMatch(clean);
    while (it.hasNext()) {
      const QString fp = it.next().captured(1).toLower();
      if (!m_discoveredFingerprints.contains(fp) &&
          m_discoveredFingerprints.size() < 16) {
        m_discoveredFingerprints.append(fp);
      }
    }
  }
  if (changedLog)
    emit logChanged();
}

QJsonObject CrossComputerInput::headlessReport() const {
  QString err;
  QString toml;
  const bool profileValid = validateConfiguration(false, &err, &toml);
  int activePeers = 0;
  for (const QVariant &v : m_peers) {
    if (v.toMap().value("enabled", true).toBool())
      ++activePeers;
  }
  return QJsonObject{
      {"valid", providerAvailable() && profileValid},
      {"provider", QStringLiteral("lan-mouse")},
      {"providerAvailable", providerAvailable()},
      {"providerPath", m_providerPath},
      {"alternateProviders", QJsonArray::fromStringList(m_alternateProviders)},
      {"waylandReady", m_waylandReady},
      {"hyprlandReady", m_hyprlandReady},
      {"inputCapturePortal", m_inputCapturePortal},
      {"profileValid", profileValid},
      {"listenPort", m_listenPort},
      {"releaseBind", releaseChordForPreset(m_releasePreset)},
      {"peerCount", int(m_peers.size())},
      {"activePeerCount", activePeers},
      {"configPath", m_configPath},
      {"error", !profileValid ? err
                              : (!providerAvailable()
                                     ? tr("lan-mouse is not installed (pacman -S lan-mouse).")
                                     : QString())},
  };
}
