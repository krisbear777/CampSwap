#pragma once

#include "adminmanager.h"
#include "authmanager.h"
#include "messagemanager.h"
#include "ordermanager.h"
#include "productmanager.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QTcpServer>
#include <QUdpSocket>
#include <QtHttpServer/QHttpServer>

class MarketServer : public QObject
{
    Q_OBJECT

public:
    explicit MarketServer(QObject *parent = nullptr);

    bool start(quint16 port, QString *error = nullptr);
    quint16 port() const;

private:
    QJsonObject dispatch(const QString &action,
                         const QJsonObject &params,
                         const QString &token);
    QJsonObject handleRpc(const QByteArray &body);

    QHttpServer m_http;
    QTcpServer m_tcpServer;
    QUdpSocket *m_discoverySocket = nullptr;
    AuthManager m_auth;
    ProductManager m_products;
    OrderManager m_orders;
    AdminManager m_admin;
    MessageManager m_messages;
    struct Session {
        QString studentId;
        QString salt;
    };
    QHash<QString, Session> m_sessions;
    QString m_instanceId;
    quint16 m_port = 0;
};
