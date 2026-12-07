#include "commandhelper.h"
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>
#include <algorithm>
#include <numeric>

namespace {
// Restrict lookup to literal command basenames, including common version suffixes.
bool validName(const QString &name) {
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9_][A-Za-z0-9_.+-]{0,127}\\z"));
    return pattern.match(name).hasMatch();
}
int distance(const QString &a, const QString &b) {
    if (a.size() == b.size()) {
        for (int i = 0; i + 1 < a.size(); ++i) {
            QString swapped = a;
            const auto first = swapped[i]; swapped[i] = swapped[i + 1]; swapped[i + 1] = first;
            if (swapped == b) return 1;
        }
    }
    QVector<int> row(b.size() + 1);
    std::iota(row.begin(), row.end(), 0);
    for (int i = 1; i <= a.size(); ++i) {
        int diagonal = row[0]; row[0] = i;
        for (int j = 1; j <= b.size(); ++j) {
            const int old = row[j];
            row[j] = std::min({row[j] + 1, row[j - 1] + 1,
                              diagonal + (a[i - 1] == b[j - 1] ? 0 : 1)});
            diagonal = old;
        }
    }
    return row.back();
}
}

int commandHelperMain(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QCommandLineParser parser;
    parser.setApplicationDescription("Fox — Command Helper. Read-only local lookup; never executes or installs suggestions.");
    parser.addHelpOption();
    parser.addOption({"json", "Print a JSON result"});
    parser.addPositionalArgument("command", "command-not-found");
    parser.addPositionalArgument("name", "One command basename (not a shell command line)");
    parser.process(app);
    const auto args = parser.positionalArguments();
    if (args.size() != 2 || !validName(args.value(1))) {
        QTextStream(stderr) << "Usage: westfarthing command-not-found [--json] -- command-name\n"
                               "Use one command basename, up to 128 ASCII characters.\n";
        return 2;
    }
    const QString name = args[1];
    QJsonArray suggestions, packages;
    QSet<QString> seen;
    QList<QPair<int, QString>> matches;
    bool installed = false;
    bool scanLimited = false;
    QElapsedTimer scanTime; scanTime.start();
    int entries = 0;
    // Empty and relative PATH entries can refer to untrusted working directories.
    // Never scan those, and never follow executable files to run them.
    for (const auto &dir : qEnvironmentVariable("PATH").split(':', Qt::SkipEmptyParts)) {
        if (!QDir::isAbsolutePath(dir)) continue;
        QDirIterator it(dir, QDir::Files | QDir::Executable | QDir::NoDotAndDotDot);
        while (it.hasNext()) {
            if (++entries > 20000 || scanTime.elapsed() > 500) { scanLimited = true; break; }
            it.next();
            const auto candidate = it.fileName();
            if (!validName(candidate) || seen.contains(candidate)) continue;
            seen.insert(candidate);
            if (candidate == name) installed = true;
            if (qAbs(candidate.size() - name.size()) > 2) continue;
            const int score = distance(name, candidate);
            if (score > 0 && score <= (name.size() < 5 ? 1 : 2)) matches.append({score, candidate});
        }
        if (scanLimited) break;
    }
    std::sort(matches.begin(), matches.end());
    for (int i = 0; i < std::min(5, int(matches.size())); ++i) suggestions.append(matches[i].second);

    QString status = "ok", error;
    const auto pacman = QStandardPaths::findExecutable("pacman");
    if (pacman.isEmpty()) {
        status = "unavailable"; error = "pacman is unavailable; installed-command suggestions are still shown.";
    } else {
        QProcess process;
        auto env = QProcessEnvironment::systemEnvironment(); env.insert("LC_ALL", "C");
        process.setProcessEnvironment(env);
        process.setStandardInputFile(QProcess::nullDevice());
        QEventLoop loop;
        QTimer timeout; timeout.setSingleShot(true);
        QByteArray output, diagnostics;
        bool timedOut = false, oversized = false;
        auto drain = [&] {
            output += process.readAllStandardOutput();
            diagnostics += process.readAllStandardError();
            if (output.size() + diagnostics.size() > 1024 * 1024) {
                oversized = true; process.kill();
            }
        };
        QObject::connect(&process, &QProcess::readyReadStandardOutput, &loop, drain);
        QObject::connect(&process, &QProcess::readyReadStandardError, &loop, drain);
        QObject::connect(&process, &QProcess::finished, &loop, &QEventLoop::quit);
        QObject::connect(&process, &QProcess::errorOccurred, &loop, [&](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) loop.quit();
        });
        QObject::connect(&timeout, &QTimer::timeout, &loop, [&] { timedOut = true; process.kill(); });
        // Exact repository paths avoid regex injection and non-command filename matches.
        process.start(pacman, {"-F", "--machinereadable", "--", "usr/bin/" + name, "usr/sbin/" + name});
        timeout.start(3000);
        loop.exec(); drain();
        timeout.stop();
        if (timedOut || oversized || process.exitStatus() != QProcess::NormalExit ||
            process.error() == QProcess::FailedToStart || process.exitCode() > 1) {
            status = "error";
            error = timedOut ? "Package lookup timed out after 3 seconds." : "Package lookup failed or exceeded its output limit.";
        } else {
            // pacman can return success while warning about missing repository files databases.
            if (!diagnostics.trimmed().isEmpty()) {
                status = "incomplete";
                error = "Package lookup reported warnings; results may be incomplete. Run pacman -F manually to diagnose. If files databases are missing or stale, refresh with sudo pacman -Fy.";
            }
            QSet<QString> owners;
            for (const auto &line : output.split('\n')) {
                const auto fields = line.split('\0');
                if (fields.size() != 4) continue;
                const auto repo = QString::fromUtf8(fields[0]);
                const auto package = QString::fromUtf8(fields[1]);
                const auto path = QString::fromUtf8(fields[3]);
                if (!validName(repo) || !validName(package) ||
                    (path != "usr/bin/" + name && path != "usr/sbin/" + name)) continue;
                const auto owner = repo + "/" + package;
                if (!owners.contains(owner) && packages.size() < 20) {
                    owners.insert(owner);
                    packages.append(QJsonObject{{"repository", repo}, {"package", package}, {"path", path}});
                }
            }
        }
    }
    QJsonObject result{{"command", name}, {"installed", installed}, {"suggestions", suggestions},
        {"packages", packages}, {"packageStatus", status}, {"error", error}, {"scanLimited", scanLimited}};
    if (parser.isSet("json")) QTextStream(stdout) << QJsonDocument(result).toJson();
    else {
        QTextStream out(stdout);
        out << "Fox — Command Helper: " << name << '\n';
        if (installed) out << "An executable with this name exists on PATH; check your shell environment.\n";
        for (const auto &candidate : suggestions) out << "Similar installed command: " << candidate.toString() << '\n';
        for (const auto &value : packages) {
            const auto p = value.toObject();
            out << "Package: " << p["repository"].toString() << '/' << p["package"].toString()
                << " (" << p["path"].toString() << ")\n";
        }
        if (packages.isEmpty() && status == "ok") out << "No matching package in the local files databases.\n";
        if (!packages.isEmpty()) out << "Review packages before installing them with your package manager. Nothing was installed.\n";
        if (scanLimited) out << "Installed-command scan reached its time or entry limit.\n";
    }
    if (!error.isEmpty()) QTextStream(stderr) << error << '\n';
    return status == "ok" ? 0 : 1;
}
