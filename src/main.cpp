#include "autoeq.h"
#include "cli.h"
#include "controller.h"
#include "shell.h"
#include "spectrum.h"
#include "streams.h"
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
#include <QTranslator>
#include <cstdio>

// Single instance: CLI commands (and a second launch) go to the running
// instance over a socket in $XDG_RUNTIME_DIR, which only this user can reach.
static QString socketPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/suzune.sock";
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

int main(int argc, char *argv[])
{
    QStringList args;
    for (int i = 1; i < argc; ++i) args << QString::fromLocal8Bit(argv[i]);
    const bool headless = args.removeAll("--headless") > 0;

    if (!args.isEmpty()) { // CLI
        QCoreApplication app(argc, argv);
        setNames();
        if (int code = sendToRunning(args); code >= 0) return code;
        Controller eq(false); // nobody running: edit the stored state directly
        QTextStream out(stdout);
        return runCli(eq, nullptr, args, QDir::current(), out);
    }

    QApplication app(argc, argv); // widgets only for the tray menu
    // zh_TW → suzune_zh_TW, zh_HK/zh_MO → zh_Hant, zh_CN/zh_SG → zh_Hans; English otherwise.
    QTranslator translator;
    if (translator.load(QLocale(), "suzune", "_", ":/i18n")) app.installTranslator(&translator);
    setNames();
    if (sendToRunning({"show"}) >= 0) return 0;

    app.setApplicationDisplayName("Suzune Simpletune");
    app.setDesktopFileName("suzune");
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
    Shell shell(&eq);
    Streams streams(&eq);
    AutoEqSearch autoeq(&eq);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("eq", &eq);
    engine.rootContext()->setContextProperty("spectrum", &spectrum);
    engine.rootContext()->setContextProperty("shell", &shell);
    engine.rootContext()->setContextProperty("streams", &streams);
    engine.rootContext()->setContextProperty("autoeq", &autoeq);
    engine.addImageProvider("appicon", new AppIconProvider); // engine owns it
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    auto show = [&] {
        if (engine.rootObjects().isEmpty()) { engine.loadFromModule("Suzune", "Main"); return; }
        if (auto *w = qobject_cast<QQuickWindow *>(engine.rootObjects().first())) {
            w->show();
            w->raise();
            w->requestActivate();
        }
    };
    QObject::connect(&shell, &Shell::showWindowRequested, &app, show);
    QObject::connect(&shell, &Shell::toggleWindowRequested, &app, [&] {
        auto *w = engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine.rootObjects().first());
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
