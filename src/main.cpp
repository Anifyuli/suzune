#include "autoeq.h"
#include "backend.h"
#include "cli.h"
#include "controller.h"
#include "shell.h"
#include "spectrum.h"
#include "streams.h"
#include <QPixmapCache>
#include <QTimer>
#include <memory>
#ifdef __GLIBC__
#include <malloc.h>
#endif
#include <QApplication>
#include <QFontDatabase>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QSettings>
#include <QSysInfo>
#include <QTranslator>
#include <cstdio>
#include <unistd.h>

// Single instance: CLI commands (and a second launch) go to the running
// instance over a socket in $XDG_RUNTIME_DIR, which only this user can reach.
static QString socketPath()
{
    // In a Flatpak only this folder is shared between two launches.
    const QString flatpak = qEnvironmentVariable("FLATPAK_ID");
    return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + (flatpak.isEmpty() ? "" : "/app/" + flatpak) + "/suzune.sock";
}

static void setNames()
{
    QCoreApplication::setOrganizationName("Suzune");
    QCoreApplication::setApplicationName("Simpletune");
    QCoreApplication::setApplicationVersion(SUZUNE_VERSION); // from CMake's project() version
}

// Returns the exit code, or -1 if no instance is running.
static int sendToRunning(const QStringList &args)
{
    QLocalSocket s;
    s.connectToServer(socketPath());
    if (!s.waitForConnected(500)) return -1;
    const QJsonObject req{{"cwd", QDir::currentPath()}, {"args", QJsonArray::fromStringList(args)}};
    s.write(QJsonDocument(req).toJson(QJsonDocument::Compact) + "\n");
    QByteArray resp;
    while (s.waitForReadyRead(10000)) resp += s.readAll();
    resp += s.readAll();
    const int nl = resp.indexOf('\n');
    if (nl < 0) return 1;
    const int code = resp.left(nl).toInt();
    std::fputs(resp.mid(nl + 1).constData(), code ? stderr : stdout);
    return code;
}

// restart: what to start in place of this process once everything here is closed.
static int run(int argc, char *argv[], QByteArray &restart, bool &hidden)
{
    QStringList args;
    for (int i = 1; i < argc; ++i) args << QString::fromLocal8Bit(argv[i]);
    const bool headless = args.removeAll("--headless") > 0;
    if (args.removeAll("--verbose") > 0) { // as variables, so a restart after an update keeps them
        qputenv("QT_LOGGING_RULES", qgetenv("QT_LOGGING_RULES") + ";suzune.debug=true");
        qputenv("QT_FORCE_STDERR_LOGGING", "1"); // not to the journal
        if (qEnvironmentVariableIsEmpty("QT_MESSAGE_PATTERN")) qputenv("QT_MESSAGE_PATTERN", "%{time hh:mm:ss.zzz} %{category}: %{message}");
    }

    if (!args.isEmpty()) { // CLI
        QCoreApplication app(argc, argv);
        setNames();
        if (int code = sendToRunning(args); code >= 0) return code;
        Controller eq(false); // nobody running: edit the stored state directly
        QTextStream out(stdout);
        return runCli(eq, nullptr, args, QDir::current(), out);
    }

    setNames();
    // As the variable that Qt and KDE read, so their own dialogs match.
    if (const QString l = Shell::language(); l != "system") qputenv("LANGUAGE", l.toUtf8());
    // Before the app exists: Qt registers the name with the portal, which refuses it once
    // Shell has asked the portal for the color scheme.
    QGuiApplication::setDesktopFileName(qEnvironmentVariable("FLATPAK_ID", "suzune"));
    QApplication app(argc, argv); // widgets only for the tray menu
    // zh_TW → suzune_zh_TW, zh_HK/zh_MO → zh_Hant, zh_CN/zh_SG → zh_Hans; English otherwise.
    QTranslator translator;
    if (translator.load(QLocale(), "suzune", "_", ":/i18n")) app.installTranslator(&translator);
    if (sendToRunning({"show"}) >= 0) {
        qCDebug(lcSuzune, "already running: showed its window. To log from the start, run `suzune quit` first");
        return 0;
    }
    qCDebug(lcSuzune).noquote() << "Suzune Simpletune" << SUZUNE_VERSION << "· Qt" << qVersion() << "·" << QSysInfo::prettyProductName()
                                << "·" << app.platformName() << "·" << qEnvironmentVariable("XDG_CURRENT_DESKTOP");
    qCDebug(lcSuzune).noquote() << "language:" << QLocale().uiLanguages().join(' ') << (translator.isEmpty() ? "(English)" : translator.filePath());
    qCDebug(lcSuzune).noquote() << "settings:" << QSettings().fileName();

    app.setApplicationDisplayName("Suzune Simpletune");
    app.setWindowIcon(QIcon::fromTheme("suzune", QIcon(":/qt/qml/Suzune/data/suzune.svg")));
    app.setQuitOnLastWindowClosed(false); // closing goes to the tray; Main.qml quits otherwise
    QQuickStyle::setStyle("Material");
    // Bundled Roboto (OFL): the default UI font, so Material 3 looks right everywhere.
    // Main.qml picks it or the system font (Settings > Font).
    QFontDatabase::addApplicationFont(":/qt/qml/Suzune/data/fonts/Roboto.ttf");

    Controller eq(true);
    Spectrum spectrum;
    spectrum.setSink(eq.sink());
    QObject::connect(&eq, &Controller::stateChanged, &spectrum, [&] { spectrum.setSink(eq.sink()); });
    QObject::connect(&spectrum, &Spectrum::heard, &eq, &Controller::hear);
    Shell shell(&eq);
    Streams streams(&eq);
    AutoEqSearch autoeq(&eq), laptops(&eq, AutoEqSearch::Laptops), squig(&eq, AutoEqSearch::Squig);
    // The window is most of what Suzune weighs, so it only lives while it's used: hidden in
    // the tray for a while, it goes with its engine, and show() builds it again.
    std::unique_ptr<QQmlApplicationEngine> engine;
    QVariantMap last; // size and page, for the next one
    auto window = [&] {
        return !engine || engine->rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine->rootObjects().first());
    };
    QTimer unload;
    unload.setSingleShot(true);
    unload.setInterval(30000); // long enough that showing and hiding it in turns stays instant
    QObject::connect(&unload, &QTimer::timeout, &app, [&] {
        QQuickWindow *w = window();
        if (!w || w->isVisible()) return;
        last = {{"page", w->property("page")}};
        if (w->windowStates() & Qt::WindowMaximized) last["visibility"] = QWindow::Maximized;
        else last.insert({{"width", w->width()}, {"height", w->height()}});
        engine.reset();
        QPixmapCache::clear();
#ifdef __GLIBC__
        malloc_trim(0); // glibc keeps freed memory otherwise
#endif
    });
    QObject::connect(&shell, &Shell::restartRequested, &app, [&](bool show) {
        hidden = !show && !(window() && window()->isVisible());
        restart = QFile::encodeName(Shell::program());
        QMetaObject::invokeMethod(&app, &QCoreApplication::quit, Qt::QueuedConnection);
    });
    auto show = [&] {
        if (shell.updated()) { emit shell.restartRequested(); return; } // open the new version instead
        if (QQuickWindow *w = window()) {
            w->show();
            w->raise();
            w->requestActivate();
            return;
        }
        engine = std::make_unique<QQmlApplicationEngine>();
        QQmlContext *ctx = engine->rootContext();
        ctx->setContextProperty("eq", &eq);
        ctx->setContextProperty("spectrum", &spectrum);
        ctx->setContextProperty("shell", &shell);
        ctx->setContextProperty("streams", &streams);
        ctx->setContextProperty("autoeq", &autoeq);
        ctx->setContextProperty("laptops", &laptops);
        ctx->setContextProperty("squig", &squig);
        engine->addImageProvider("appicon", new AppIconProvider); // engine owns it
        QObject::connect(engine.get(), &QQmlApplicationEngine::objectCreationFailed, &app,
                         [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
        engine->setInitialProperties(last);
        engine->loadFromModule("Suzune", "Main");
        if (QQuickWindow *w = window())
            QObject::connect(w, &QWindow::visibleChanged, &unload, [&](bool on) { on ? unload.stop() : unload.start(); });
    };
    QObject::connect(&shell, &Shell::showWindowRequested, &app, show);
    QObject::connect(&shell, &Shell::toggleWindowRequested, &app, [&] {
        QQuickWindow *w = window();
        if (w && w->isVisible()) w->hide();
        else show();
    });

    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(socketPath()); // stale socket: connecting above failed
    if (!server.listen(socketPath())) qWarning("CLI socket unavailable: %s", qPrintable(server.errorString()));
    QObject::connect(&server, &QLocalServer::newConnection, &app, [&] {
        QLocalSocket *c = server.nextPendingConnection();
        QObject::connect(c, &QLocalSocket::disconnected, c, &QObject::deleteLater);
        QObject::connect(c, &QLocalSocket::readyRead, c, [&, c] {
            if (!c->canReadLine()) return;
            const auto req = QJsonDocument::fromJson(c->readLine()).object();
            QStringList a;
            for (const auto &v : req["args"].toArray()) a << v.toString();
            QString text;
            int code = 0;
            if (a == QStringList{"show"}) {
                show();
            } else {
                QTextStream out(&text);
                qCDebug(lcSuzune).noquote() << "command:" << a.join(' ');
                code = runCli(eq, &shell, a, QDir(req["cwd"].toString()), out);
                out.flush();
            }
            c->write(QByteArray::number(code) + "\n" + text.toUtf8());
            c->disconnectFromServer();
        });
    });

    if (!headless) show();
    return app.exec();
}

int main(int argc, char *argv[])
{
    QByteArray restart;
    bool hidden = false;
    const bool hadLanguage = qEnvironmentVariableIsSet("LANGUAGE");
    const QByteArray language = qgetenv("LANGUAGE");
    const int code = run(argc, argv, restart, hidden);
    if (restart.isEmpty()) return code;
    hadLanguage ? qputenv("LANGUAGE", language) : qunsetenv("LANGUAGE"); // run() may have set another
    execl(restart.constData(), restart.constData(), hidden ? "--headless" : nullptr, static_cast<char *>(nullptr));
    std::perror("suzune: could not start the updated version");
    return 1;
}
