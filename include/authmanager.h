#pragma once

#include <QString>
#include <QVariantMap>

class AuthManager
{
public:
    struct Result
    {
        bool ok = false;
        QString message;
        QVariantMap user;
    };

    Result login(const QString &studentId, const QString &password);
    Result registerUser(const QString &studentId,
                        const QString &name,
                        const QString &password,
                        const QString &confirmPassword,
                        const QString &contact);

    bool updateProfile(const QString &studentId,
                       const QString &name,
                       const QString &contact,
                       QString *error);

    bool changePassword(const QString &studentId,
                        const QString &oldPassword,
                        const QString &newPassword,
                        const QString &confirmPassword,
                        QString *error);

    QVariantMap userById(const QString &studentId) const;
};
