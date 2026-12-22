#include "appbackend.h"
#include "database.h"
#include "marketserver.h"
#include "utils.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStringList>

namespace {

struct Options
{
    bool server = false;
    bool help = false;
    quint16 port = 8080;
    QString connectAddress;
    QString dataDir;
};

void printUsage()
{
    qInfo().noquote()
        << QStringLiteral("CampSwap 使用说明：\n"
                          "  单机模式（默认）：直接运行，使用本机数据库\n"
                          "  服务端模式：./appCampSwap --server [--port 8080]\n"
                          "  客户端模式：./appCampSwap --connect <服务端IP>:<端口>\n"
                          "  示例：./appCampSwap --connect 192.168.1.20:8080\n"
                          "  数据目录：./appCampSwap --data-dir <目录>（服务端/单机模式使用）\n"
                          "  也可在登录页点击“连接设置”在界面内切换单机/局域网模式。");
}

Options parseOptions(int argc, char *argv[])
{
    Options options;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QStringLiteral("--help") || arg == QStringLiteral("-h")) {
            options.help = true;
        } else if (arg == QStringLiteral("--server") || arg == QStringLiteral("-s")) {
            options.server = true;
        } else if (arg == QStringLiteral("--port") && i + 1 < argc) {
            bool ok = false;
            const uint port = QString::fromLocal8Bit(argv[++i]).toUInt(&ok);
            if (ok && port > 0 && port <= 65535)
                options.port = quint16(port);
        } else if (arg.startsWith(QStringLiteral("--port="))) {
            bool ok = false;
            const uint port = arg.mid(7).toUInt(&ok);
            if (ok && port > 0 && port <= 65535)
                options.port = quint16(port);
        } else if (arg == QStringLiteral("--connect") && i + 1 < argc) {
            options.connectAddress = QString::fromLocal8Bit(argv[++i]);
        } else if (arg.startsWith(QStringLiteral("--connect="))) {
            options.connectAddress = arg.mid(10);
        } else if (arg == QStringLiteral("--data-dir") && i + 1 < argc) {
            options.dataDir = QString::fromLocal8Bit(argv[++i]);
        } else if (arg.startsWith(QStringLiteral("--data-dir="))) {
            options.dataDir = arg.mid(11);
        }
    }
    return options;
}

void printServerAddresses(quint16 port)
{
    qInfo().noquote() << QStringLiteral("本机访问：http://127.0.0.1:%1").arg(port);

    const QList<QHostAddress> addresses = QNetworkInterface::allAddresses();
    for (const QHostAddress &address : addresses) {
        if (address.protocol() != QAbstractSocket::IPv4Protocol
            || address.isLoopback()) {
            continue;
        }
        qInfo().noquote()
            << QStringLiteral("局域网访问：http://%1:%2").arg(address.toString()).arg(port);
        qInfo().noquote()
            << QStringLiteral("组员客户端命令：./appCampSwap --connect %1:%2")
                   .arg(address.toString())
                   .arg(port);
    }
}

}

int main(int argc, char *argv[])
{
    const Options options = parseOptions(argc, argv);

    if (options.help) {
        printUsage();
        return 0;
    }

    if (!options.dataDir.isEmpty())
        Utils::setDataDir(options.dataDir);

    if (options.server) {
        QCoreApplication app(argc, argv);
        app.setOrganizationName(QStringLiteral("CQNU"));
        app.setOrganizationDomain(QStringLiteral("cqnu.edu.cn"));
        app.setApplicationName(QStringLiteral("CampusMarket"));

        QString databaseError;
        if (!Database::instance().init(&databaseError)) {
            qCritical("Database initialization failed: %s",
                      qPrintable(databaseError));
            return -1;
        }

        MarketServer server;
        QString serverError;
        if (!server.start(options.port, &serverError)) {
            qCritical("Server start failed: %s", qPrintable(serverError));
            return -1;
        }

        qInfo().noquote()
            << QStringLiteral("CampSwap 局域网服务端已启动，端口 %1").arg(server.port());
        qInfo().noquote() << QStringLiteral("数据目录：%1").arg(Utils::dataDir());
        printServerAddresses(server.port());
        qInfo().noquote() << QStringLiteral("按 Ctrl+C 停止服务端");
        return app.exec();
    }

    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("CQNU"));
    app.setOrganizationDomain(QStringLiteral("cqnu.edu.cn"));
    app.setApplicationName(QStringLiteral("CampusMarket"));

    QQuickStyle::setStyle(QStringLiteral("Material"));

    AppBackend backend;
    if (!options.connectAddress.isEmpty()) {
        if (!backend.setRemoteServer(options.connectAddress)) {
            qCritical().noquote()
                << QStringLiteral("服务端地址无效：%1").arg(options.connectAddress);
            return -1;
        }
    }

    if (!backend.remoteMode()) {
        QString databaseError;
        if (!Database::instance().init(&databaseError)) {
            qCritical("Database initialization failed: %s",
                      qPrintable(databaseError));
            return -1;
        }
        qInfo().noquote() << QStringLiteral("本地单机模式");
    } else {
        qInfo().noquote()
            << QStringLiteral("已固定连接局域网服务端：%1")
                   .arg(backend.serverAddress());
    }

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("CampSwap"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty())
        return -1;

    return app.exec();
}
