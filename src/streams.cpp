#include "streams.h"
#include "backend.h"
#include "controller.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QStandardPaths>
#include <QUrl>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>

static QStringList excluded() { return QSettings().value("excluded").toStringList(); }

// ------------------------------------------------------------- app icons
// Works for every way an app gets installed: distro packages, Flatpak, Snap,
// AppImage (integrated by AppImageLauncher / appimaged / Gear Lever) and
// ~/.local installs. The best key is the app's desktop-file id, which the
// systemd scope/service of the process carries; else we match names.

namespace {
struct DesktopEntry { QString id, icon, exec, execPath, wmClass, name; };

QList<DesktopEntry> &desktopIndex(bool refresh = false)
{
    static QList<DesktopEntry> index;
    static qint64 built = 0;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (!index.isEmpty() && !(refresh && now - built > 10)) return index;
    built = now;
    index.clear();
    const QString home = QDir::homePath();
    QStringList dirs = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation); // XDG_DATA_DIRS + ~/.local
    dirs << home + "/.local/share/flatpak/exports/share/applications" << "/var/lib/flatpak/exports/share/applications"
         << "/var/lib/snapd/desktop/applications";
    dirs.removeDuplicates();
    for (const QString &dir : dirs) {
        QDirIterator it(dir, {"*.desktop"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QFile f(it.next());
            if (!f.open(QIODevice::ReadOnly)) continue;
            DesktopEntry e;
            e.id = QDir(dir).relativeFilePath(f.fileName()).chopped(8).replace('/', '-');
            bool main = false;
            for (const QByteArray &raw : f.readAll().split('\n')) {
                const QString line = QString::fromUtf8(raw).trimmed();
                if (line.startsWith('[')) { main = line == "[Desktop Entry]"; continue; }
                if (!main) continue;
                const QString key = line.section('=', 0, 0).trimmed(), val = line.section('=', 1).trimmed();
                if (key == "Icon") e.icon = val;
                else if (key == "StartupWMClass") e.wmClass = val;
                else if (key == "Name") e.name = val;
                else if (key == "Exec") {
                    // First word that isn't an env assignment or a wrapper: the program.
                    for (const QString &w : QProcess::splitCommand(val)) {
                        if (w.contains('=') || w == "env" || w.startsWith('-')) continue;
                        e.execPath = w;
                        e.exec = QFileInfo(w).fileName();
                        break;
                    }
                }
            }
            if (!e.icon.isEmpty() && std::none_of(index.begin(), index.end(), [&](auto &x) { return x.id == e.id; }))
                index << e; // first dir wins, like the XDG spec
        }
    }
    return index;
}

bool iconExists(const QString &icon)
{
    return icon.startsWith('/') ? QFile::exists(icon) : QIcon::hasThemeIcon(icon);
}

// Desktop-file ids and package hints from the process: its systemd unit and environment.
QStringList processHints(const QString &pid, QString *appImage)
{
    QStringList ids;
    if (pid.isEmpty()) return ids;
    QFile cg("/proc/" + pid + "/cgroup");
    if (cg.open(QIODevice::ReadOnly)) {
        const QString unit = QString::fromUtf8(cg.readAll()).trimmed().section('/', -1);
        static const QRegularExpression flatpak(R"(^app-flatpak-(.+)-\d+\.scope$)");
        static const QRegularExpression snap(R"(^snap\.([^.]+)\.([^.]+)[.-])");
        // systemd's XDG convention: app[-<launcher>]-<desktop id>[@<random>].service | -<random>.scope
        static const QRegularExpression app(R"(^app-(.+?)(?:@[^.]*\.service|-\d+\.scope|\.scope|\.service)$)");
        if (auto m = flatpak.match(unit); m.hasMatch()) ids << m.captured(1);
        else if (auto m = snap.match(unit); m.hasMatch()) ids << m.captured(1) + "_" + m.captured(2) << m.captured(1);
        else if (auto m = app.match(unit); m.hasMatch()) {
            QString id = m.captured(1).replace("\\x2d", "-");
            ids << id;
            if (id.contains('-')) ids << id.section('-', 1); // drop a launcher prefix (gnome-, kde-...)
        }
    }
    QFile env("/proc/" + pid + "/environ");
    if (env.open(QIODevice::ReadOnly))
        for (const QByteArray &kv : env.readAll().split('\0')) {
            if (kv.startsWith("FLATPAK_ID=")) ids << QString::fromUtf8(kv.mid(11));
            else if (kv.startsWith("SNAP_NAME=")) ids << QString::fromUtf8(kv.mid(10));
            else if (kv.startsWith("APPIMAGE=") && appImage) *appImage = QString::fromUtf8(kv.mid(9));
        }
    return ids;
}

QString findIcon(const QJsonObject &props)
{
    static QHash<QString, QString> cache;
    const QString pid = props["application.process.id"].toString();
    QString appImage;
    const QStringList ids = processHints(pid, &appImage);
    QStringList names{props["application.icon_name"].toString(), props["pipewire.access.portal.app_id"].toString(),
                      props["application.id"].toString(), props["application.process.binary"].toString(),
                      props["node.name"].toString(), props["application.name"].toString()};
    names.removeAll(QString());
    const QString key = ids.join('|') + '#' + appImage + '#' + names.join('|');
    if (auto it = cache.constFind(key); it != cache.cend()) return *it;

    auto lookup = [&](bool refresh) -> QString {
        const auto &index = desktopIndex(refresh);
        auto ok = [](const DesktopEntry &e) { return iconExists(e.icon); };
        for (const QString &id : ids) // exact desktop id from the process: the surest match
            for (const auto &e : index)
                if (e.id.compare(id, Qt::CaseInsensitive) == 0 && ok(e)) return e.icon;
        if (!appImage.isEmpty())
            for (const auto &e : index)
                if (e.execPath == appImage && ok(e)) return e.icon;
        for (const QString &n : names)
            for (const auto &e : index)
                if ((e.id.compare(n, Qt::CaseInsensitive) == 0 || e.id.endsWith("." + n, Qt::CaseInsensitive)
                     || e.wmClass.compare(n, Qt::CaseInsensitive) == 0 || e.exec.compare(n, Qt::CaseInsensitive) == 0
                     || e.name.compare(n, Qt::CaseInsensitive) == 0) && ok(e))
                    return e.icon;
        return {};
    };
    QString icon = lookup(false);
    if (icon.isEmpty()) icon = lookup(true); // maybe installed since we indexed
    if (icon.isEmpty())                       // no desktop file: try the names as theme icons
        for (const QString &n : ids + names)
            if (QIcon::hasThemeIcon(n.toLower())) { icon = n.toLower(); break; }
    cache.insert(key, icon);
    return icon;
}
} // namespace

QPixmap AppIconProvider::requestPixmap(const QString &id, QSize *size, const QSize &requested)
{
    const QString name = QUrl::fromPercentEncoding(id.toUtf8());
    const QIcon icon = name.startsWith('/') ? QIcon(name) : QIcon::fromTheme(name);
    const QPixmap pm = icon.pixmap(requested.isValid() ? requested : QSize(64, 64));
    if (size) *size = pm.size();
    return pm;
}

Streams::Streams(Controller *eq, QObject *parent) : QObject(parent), eq_(eq)
{
    // Flatpak / Snap icons live outside the usual theme dirs on some setups.
    const QString home = QDir::homePath();
    QIcon::setThemeSearchPaths(QIcon::themeSearchPaths() << home + "/.local/share/flatpak/exports/share/icons"
                                                         << "/var/lib/flatpak/exports/share/icons");
    QIcon::setFallbackSearchPaths(QIcon::fallbackSearchPaths() << "/var/lib/snapd/desktop/icons" << "/usr/share/pixmaps"
                                                               << home + "/.local/share/icons");
    debounce_.setSingleShot(true);
    debounce_.setInterval(150);
    connect(&debounce_, &QTimer::timeout, this, &Streams::refresh);
    connect(&sub_, &QProcess::readyReadStandardOutput, this, [this] {
        if (sub_.readAllStandardOutput().contains("sink-input")) debounce_.start();
    });
    connect(eq_, &Controller::stateChanged, &debounce_, qOverload<>(&QTimer::start));
    sub_.start("pactl", {"subscribe"});
    refresh();
}

Streams::~Streams()
{
    sub_.kill();
    sub_.waitForFinished(500);
}

void Streams::refresh()
{
    QHash<int, QString> sinks; // index -> name
    for (const QString &line : run("pactl", {"list", "short", "sinks"}).split('\n'))
        sinks[line.section('\t', 0, 0).toInt()] = line.section('\t', 1, 1);

    const QStringList ex = excluded();
    const QString own = QString::number(QCoreApplication::applicationPid());
    static const QRegularExpression spec(R"(^([a-z])\D*(\d+)\S*\s+(\d+)ch\s+(\d+)Hz)");
    QVariantList ids, list;
    for (const QJsonValue &v : QJsonDocument::fromJson(run("pactl", {"-f", "json", "list", "sink-inputs"}).toUtf8()).array()) {
        const QJsonObject o = v.toObject(), props = o["properties"].toObject();
        // Skip our own EQ streams (PipeWire filter-chain output, PulseAudio backend).
        if (props["node.name"].toString().startsWith(kSink) || props["application.process.id"].toString() == own) continue;

        const int index = o["index"].toInt();
        const QString app = props["application.name"].toString(props["node.name"].toString());
        const QString sink = sinks.value(o["sink"].toInt());
        const bool isEx = ex.contains(app);

        // Keep routing in step with "Exclude" while the EQ is on; streams on other devices are left alone.
        if (eq_->enabled() && !eq_->sink().isEmpty()) {
            if (isEx && sink == kSink) run("pactl", {"move-sink-input", QString::number(index), eq_->sink()});
            else if (!isEx && sink == eq_->sink()) run("pactl", {"move-sink-input", QString::number(index), kSink});
        }

        double vol = 0;
        const QJsonObject chans = o["volume"].toObject();
        for (const QJsonValue &c : chans) vol += c.toObject()["value"].toDouble();
        vol = chans.isEmpty() ? 100 : vol / chans.size() / 65536 * 100;

        QStringList info{o["corked"].toBool() ? tr("Paused") : tr("Playing")};
        if (const auto m = spec.match(o["sample_specification"].toString()); m.hasMatch())
            info << m.captured(1).toUpper() + m.captured(2)
                 << QString::number(m.captured(4).toDouble() / 1000, 'f', 1) + " kHz"
                 << tr("%n channel(s)", nullptr, m.captured(3).toInt());
        info << QString::number((o["buffer_latency_usec"].toDouble() + o["sink_latency_usec"].toDouble()) / 1000, 'f', 1) + " ms";

        ids << index;
        list << QVariantMap{{"index", index},
                            {"app", app},
                            {"title", props["media.name"].toString()},
                            {"icon", QString::fromUtf8(QUrl::toPercentEncoding(findIcon(props)))},
                            {"info", info.join(" · ")},
                            {"volume", vol},
                            {"muted", o["mute"].toBool()},
                            {"excluded", isEx}};
    }
    if (ids != ids_) { ids_ = ids; emit idsChanged(); }
    if (list != list_) { list_ = list; emit listChanged(); }
}

void Streams::setVolume(int index, double percent)
{
    QProcess::startDetached("pactl", {"set-sink-input-volume", QString::number(index),
                                      QString::number(qRound(qBound(0.0, percent, 150.0))) + "%"});
}

void Streams::setMuted(int index, bool muted)
{
    QProcess::startDetached("pactl", {"set-sink-input-mute", QString::number(index), muted ? "1" : "0"});
}

void Streams::setExcluded(const QString &app, bool on)
{
    QStringList ex = excluded();
    ex.removeAll(app);
    if (on) ex << app;
    QSettings().setValue("excluded", ex);
    refresh(); // moves the app's streams right away
}
