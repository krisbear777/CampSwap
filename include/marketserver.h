#pragma once

#include "adminmanager.h"
#include "authmanager.h"
#include "ordermanager.h"
#include "productmanager.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QTcpServer>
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
    AuthManager m_auth;
    ProductManager m_products;
    OrderManager m_orders;
    AdminManager m_admin;
    struct Session {
        QString studentId;
        QString salt;
    };
    QHash<QString, Session> m_sessions;
    quint16 m_port = 0;
};
