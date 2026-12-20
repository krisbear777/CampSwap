#pragma once

#include <QVariantList>
#include <QVariantMap>

namespace PasswordRecovery {

QVariantMap request(const QString &studentId, const QString &name, const QString &contact);
QVariantMap status(const QString &studentId, const QString &ticket);
QVariantMap reset(const QString &studentId, const QString &ticket,
                  const QString &password, const QString &confirmation);
QVariantList pending();
QVariantMap review(const QString &adminId, int requestId, bool approve);

}
