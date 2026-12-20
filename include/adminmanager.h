#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

class AdminManager
{
public:
    QVariantList listUsers(const QString &keyword = QString()) const;
    bool setUserBanned(const QString &studentId, bool banned, QString *error);
    QVariantMap statistics() const;
};
