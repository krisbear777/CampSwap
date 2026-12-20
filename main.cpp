#include "src/appbackend.h"
#include "src/database.h"
#include "src/marketserver.h"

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
    quint16 port = 8080;
    QString connectAddress;
};

Options parseOptions(int argc, char *argv[])
{
    Options options;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QStringLiteral("--server") || arg == QStringLiteral("-s")) {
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
        printServerAddresses(server.port());
        qInfo().noquote() << QStringLiteral("按 Ctrl+C 停止服务端");
        return app.exec();
    }

    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("CQNU"));
    app.setOrganizationDomain(QStringLiteral("cqnu.edu.cn"));
    app.setApplicationName(QStringLiteral("CampusMarket"));

    QQuickStyle::setStyle(QStringLiteral("Material"));

    if (options.connectAddress.isEmpty()) {
        QString databaseError;
        if (!Database::instance().init(&databaseError)) {
            qCritical("Database initialization failed: %s",
                      qPrintable(databaseError));
            return -1;
        }
    }

    AppBackend backend;
    if (!options.connectAddress.isEmpty()) {
        backend.setRemoteServer(options.connectAddress);
        qInfo().noquote()
            << QStringLiteral("连接到局域网服务端：%1")
                   .arg(backend.serverAddress());
    } else {
        qInfo().noquote() << QStringLiteral("本地单机模式");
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
