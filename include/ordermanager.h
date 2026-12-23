#pragma once

#include <QString>
#include <QVariantList>

class OrderManager
{
public:
    bool createOrder(int productId, const QString &buyerId, QString *error);
    bool completeOrder(int orderId, const QString &buyerId, QString *error);
    bool cancelOrder(int orderId, const QString &userId, QString *error);
    bool deleteOrder(int orderId, const QString &userId, QString *error);
    QVariantList listForUser(const QString &userId) const;
    int countByStatus(int status) const;
};
