#include "shell.h"
#include "controller.h"
#include <QBuffer>
#include <QClipboard>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QEvent>
#include <QFontDatabase>
#include <QFontInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QPixmap>
#include <QSettings>
#include <QTimer>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStyleHints>
#include <QSysInfo>
#include <QVariantMap>
#include <pulse/version.h>
#include <algorithm>
#include <ctime>
#include <sys/stat.h>
#include <unistd.h>
#include <cmath>

static bool inFlatpak() { return qEnvironmentVariableIsSet("FLATPAK_ID"); }

static QString autostartFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/autostart/suzune.desktop";
}

// Tray menu icon: the first name the system icon theme has (so it matches the
// desktop), else one of our bundled Material icons.
static QIcon themed(std::initializer_list<const char *> names, const char *bundled)
{
    for (const char *n : names)
        if (QIcon::hasThemeIcon(n)) return QIcon::fromTheme(n);
    return bundled ? QIcon(QString(":/qt/qml/Suzune/data/icons/") + bundled + ".svg") : QIcon();
}

// Monochrome tray icon. Installed, it comes from the icon theme by name, so the panel
// recolours it to match. Where the desktop has no such icon (AppImage, build dir), the
// bundled copy is drawn to suit its light or dark scheme instead.
static QIcon trayIcon(bool dark) // callers assume dark when unknown: most panels are
{
    // The desktop only sees a Flatpak's icons that carry its id.
    const QString name = qEnvironmentVariable("FLATPAK_ID", "suzune") + "-symbolic";
    if (QIcon::hasThemeIcon(name)) return QIcon::fromTheme(name);
    QFile f(":/qt/qml/Suzune/data/icons/suzune-symbolic.svg");
    if (!f.open(QIODevice::ReadOnly)) return QGuiApplication::windowIcon();
    const QByteArray svg = f.readAll().replace("#232629", dark ? "#fcfcfc" : "#232629");
    QIcon icon;
    for (int s : {16, 22, 24, 32, 48, 64}) { // rendered at each size: crisp, not upscaled
        QBuffer buf(const_cast<QByteArray *>(&svg));
        QImageReader r(&buf, "svg");
        r.setScaledSize(QSize(s, s));
        if (const QImage img = r.read(); !img.isNull()) icon.addPixmap(QPixmap::fromImage(img));
    }
    if (icon.isNull()) return QGuiApplication::windowIcon(); // no SVG image plugin
    return icon;
}

QString Shell::program()
{
    const QString self = QCoreApplication::applicationFilePath(), dir = qEnvironmentVariable("APPDIR");
    // Both are inherited by whatever an AppImage starts, so only believe them inside it.
    return !dir.isEmpty() && self.startsWith(dir + '/') ? qEnvironmentVariable("APPIMAGE", self) : self;
}

// Which file is at the program's path now; empty while there is none to run, or while it
// is so new that the rest of the package may still be on its way.
static QByteArray programId(bool settled)
{
    const QByteArray path = QFile::encodeName(Shell::program());
    struct stat st;
    if (stat(path, &st) != 0 || access(path, X_OK) != 0 || (settled && std::time(nullptr) - st.st_ctime < 3)) return {};
    return QByteArray::number(qulonglong(st.st_dev)) + ':' + QByteArray::number(qulonglong(st.st_ino)) + ':'
           + QByteArray::number(qlonglong(st.st_mtime));
}

Shell::Shell(Controller *eq, QObject *parent) : QObject(parent), eq_(eq), startedFrom_(programId(false))
{
    qApp->installEventFilter(this);
    icon_.setIcon(trayIcon(desktopDark(true)));
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &Shell::schemeChanged);
    // Outside KDE, the AppImage's Qt doesn't know the scheme: ask the desktop itself.
    static const QString portal = "org.freedesktop.portal.Desktop", path = "/org/freedesktop/portal/desktop",
                         settings = "org.freedesktop.portal.Settings", group = "org.freedesktop.appearance", key = "color-scheme";
    auto bus = QDBusConnection::sessionBus();
    bus.connect(portal, path, settings, "SettingChanged", this, SLOT(portalSetting(QString, QString, QDBusVariant)));
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(QDBusMessage::createMethodCall(portal, path, settings, "Read") << group << key), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        const QDBusPendingReply<QDBusVariant> r = *w;
        if (!r.isError()) portalSetting(group, key, r.value());
        w->deleteLater();
    });
    menu_.addAction(QGuiApplication::windowIcon(), tr("Show Suzune Simpletune"), this, &Shell::showWindowRequested);
    // A plain action whose icon + text show the state (sync() swaps them); click toggles.
    enable_ = menu_.addAction(QString(), this, [this] { eq_->setEnabled(!eq_->enabled()); });
    // Quick preset switch, pinned ones first. Rebuilt eagerly (not on aboutToShow):
    // the KDE/GNOME tray renders menus over D-Bus and may never emit that signal.
    presets_.setTitle(tr("Preset"));
    presets_.setToolTipsVisible(true);
    presets_.setIcon(themed({"bookmarks", "starred", "favorite"}, "star"));
    menu_.addMenu(&presets_);
    connect(eq_, &Controller::presetsChanged, this, [this] { presetsKey_.clear(); rebuildPresets(); }); // a note may have changed
    connect(eq_, &Controller::stateChanged, this, &Shell::rebuildPresets);
    rebuildPresets();
    menu_.addSeparator();
    menu_.addAction(themed({"application-exit", "system-log-out"}, nullptr), tr("Quit"), qApp, &QCoreApplication::quit);
    icon_.setContextMenu(&menu_);
    connect(&icon_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger) emit toggleWindowRequested();
    });
    connect(eq_, &Controller::stateChanged, this, &Shell::sync);
    sync();
    icon_.setVisible(tray());
}

void Shell::portalSetting(const QString &group, const QString &key, const QDBusVariant &value)
{
    if (group != "org.freedesktop.appearance" || key != "color-scheme") return;
    QVariant v = value.variant();
    if (v.canConvert<QDBusVariant>()) v = v.value<QDBusVariant>().variant(); // Read wraps it twice
    portalScheme_ = v.toInt();
    schemeChanged();
}

bool Shell::desktopDark(bool unknown) const
{
    const Qt::ColorScheme s = QGuiApplication::styleHints()->colorScheme();
    if (s != Qt::ColorScheme::Unknown) return s == Qt::ColorScheme::Dark;
    return portalScheme_ == -1 ? unknown : portalScheme_ == 1; // GNOME's light style is "no preference"
}

void Shell::schemeChanged()
{
    icon_.setIcon(trayIcon(desktopDark(true)));
    emit changed();
}

void Shell::rebuildPresets()
{
    const QStringList pinned = eq_->pinned();
    QStringList rest = eq_->presets();
    // stateChanged also fires on every slider step: only redo the menu when it would differ.
    const QString key = pinned.join('\n') + '\t' + rest.join('\n') + '\t' + eq_->preset();
    if (key == presetsKey_) return;
    presetsKey_ = key;
    presets_.clear();
    for (const QString &p : pinned) rest.removeAll(p);
    static const QIcon pin = themed({"window-pin", "pin", "emblem-favorite"}, "push_pin");
    auto add = [this, &pinned](const QString &name) {
        QAction *a = presets_.addAction(eq_->presetTitle(name).replace('&', "&&"), this, [this, name] { eq_->loadPreset(name); });
        a->setToolTip(eq_->presetHint(name)); // shown where the tray menu shows tooltips
        if (pinned.contains(name)) a->setIcon(pin);
        a->setCheckable(true);
        a->setChecked(name == eq_->preset());
    };
    for (const QString &p : pinned) add(p);
    if (!pinned.isEmpty() && !rest.isEmpty()) presets_.addSeparator();
    for (const QString &p : rest) add(p);
}

void Shell::sync()
{
    static const QIcon on = themed({"view-media-equalizer", "audio-volume-high", "multimedia-volume-control"}, "tune_fill");
    static const QIcon off = themed({"audio-volume-muted", "media-playback-pause"}, "tune");
    enable_->setIcon(eq_->enabled() ? on : off);
    enable_->setText(eq_->enabled() ? tr("Equalizer: on") : tr("Equalizer: off"));
    enable_->setToolTip(eq_->enabled() ? tr("Click to turn the equalizer off") : tr("Click to turn the equalizer on"));
    icon_.setToolTip(QString("Suzune Simpletune\n%1 · %2%3")
                         .arg(eq_->deviceLabel(), eq_->presetTitle(eq_->preset()), eq_->enabled() ? "" : tr(" (off)")));
}

bool Shell::autostart() const { return autostartOn(); }
bool Shell::autostartOn() { return inFlatpak() ? QSettings().value("autostart").toBool() : QFile::exists(autostartFile()); }

void Shell::setAutostart(bool on)
{
    if (on == autostart()) return;
    if (writeAutostart(on)) emit changed();
}

bool Shell::writeAutostart(bool on)
{
    if (inFlatpak()) { // ask the desktop, through its portal
        auto ask = QDBusMessage::createMethodCall("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
                                                  "org.freedesktop.portal.Background", "RequestBackground");
        ask << QString() << QVariantMap{{"autostart", on}, {"commandline", QStringList{"suzune", "--headless"}},
                                        {"reason", QCoreApplication::translate("Shell", "Start the equalizer on login")}};
        // ponytail: takes the request as granted; listen to its Response signal if desktops start refusing.
        if (QDBusConnection::sessionBus().call(ask).type() == QDBusMessage::ErrorMessage) return false;
        QSettings().setValue("autostart", on);
        return true;
    }
    if (on) {
        QDir().mkpath(QFileInfo(autostartFile()).path());
        QFile f(autostartFile());
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
        // Starts straight into the tray; quoted so paths with spaces work.
        f.write(QString("[Desktop Entry]\nType=Application\nName=Suzune Simpletune\n"
                        "Comment=Start the equalizer on login\nExec=\"%1\" --headless\nIcon=suzune\n"
                        "Terminal=false\nX-GNOME-Autostart-enabled=true\n")
                    .arg(program()).toUtf8());
    } else {
        QFile::remove(autostartFile());
    }
    return autostartOn() == on;
}

bool Shell::tray() const { return QSettings().value("tray", true).toBool(); }

void Shell::setTray(bool on)
{
    QSettings().setValue("tray", on);
    icon_.setVisible(on);
    emit changed();
}

bool Shell::visualizer() const { return QSettings().value("visualizer", true).toBool(); }

void Shell::setVisualizer(bool on)
{
    QSettings().setValue("visualizer", on);
    emit changed();
}

bool Shell::advanced() const { return QSettings().value("advanced", false).toBool(); }

void Shell::setAdvanced(bool on)
{
    QSettings().setValue("advanced", on);
    emit changed();
}

QString Shell::language()
{
    const QString l = QSettings().value("language").toString();
    return languages().contains(l) ? l : "system";
}

void Shell::setLanguage(const QString &code)
{
    if (code == language() || !languages().contains(code)) return;
    QSettings().setValue("language", code);
    emit changed();
    // Read once, at the start (main.cpp). Not at once: a CLI command still gets its answer.
    QTimer::singleShot(200, this, [this] { emit restartRequested(false); });
}

bool Shell::systemFont() const { return QSettings().value("systemFont", false).toBool(); }

void Shell::setSystemFont(bool on)
{
    QSettings().setValue("systemFont", on);
    emit changed();
}

QString Shell::systemFontFamily() const { return QFontDatabase::systemFont(QFontDatabase::GeneralFont).family(); }

bool Shell::updated() const
{
    const QByteArray now = programId(true);
    return !startedFrom_.isEmpty() && !now.isEmpty() && now != startedFrom_;
}

qreal Shell::fontScale() const
{
    const qreal px = QFontInfo(QFontDatabase::systemFont(QFontDatabase::GeneralFont)).pixelSize();
    // Steps of 5 %, so the rounding of a pixel size doesn't count as a wish. Limits: what fits the layout.
    return px > 0 ? std::clamp(std::round(px / (10 * 96 / 72.0) * 20) / 20, 0.85, 1.5) : 1;
}

bool Shell::eventFilter(QObject *o, QEvent *e)
{
    if (o == qApp && (e->type() == QEvent::ApplicationFontChange || e->type() == QEvent::ThemeChange)) emit changed();
    if (o == qApp && e->type() == QEvent::ApplicationActivate && updated()) emit changed(); // back from updating
    return QObject::eventFilter(o, e);
}

void Shell::copyText(const QString &text) const { QGuiApplication::clipboard()->setText(text); }

QString Shell::changelog() const
{
    QFile f(":/qt/qml/Suzune/CHANGELOG.md");
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

QVariantList Shell::techStack() const
{
    auto item = [](const QString &name, const QString &version) { return QVariantMap{{"name", name}, {"version", version}}; };
    QVariantList l;
    l << item("Qt", qVersion() == QString(QT_VERSION_STR) ? QString(qVersion())
                                                           : tr("%1 (built with %2)").arg(qVersion(), QT_VERSION_STR));
    l << item("Qt Quick Controls", tr("Material style"));
    // PipeWire: ask the installed binary ("Linked with libpipewire X"); empty if absent.
    QProcess pw;
    pw.start("pipewire", {"--version"});
    if (pw.waitForFinished(1500)) {
        static const QRegularExpression ver(R"(Linked with libpipewire ([\d.]+))");
        if (const auto m = ver.match(QString::fromUtf8(pw.readAllStandardOutput())); m.hasMatch())
            l << item("PipeWire", m.captured(1));
    }
    l << item("libpulse", QString::fromLatin1(pa_get_library_version()));
#if defined(__clang__)
    const QString compiler = QString("Clang %1.%2").arg(__clang_major__).arg(__clang_minor__);
#elif defined(__GNUC__)
    const QString compiler = QString("GCC %1.%2").arg(__GNUC__).arg(__GNUC_MINOR__);
#else
    const QString compiler = tr("unknown compiler");
#endif
    l << item("C++", QString("C++%1 · %2").arg(__cplusplus / 100 % 100).arg(compiler));
    l << item("CMake", SUZUNE_CMAKE_VERSION);
    l << item(tr("System"), QSysInfo::prettyProductName() + " · " + QSysInfo::kernelType() + " " + QSysInfo::kernelVersion());
    return l;
}
