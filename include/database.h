#pragma once

#include <QSqlDatabase>
#include <QString>

class Database
{
public:
    static Database &instance();
    static QString initialAdminPassword() { return QStringLiteral("admin123"); }

    bool init(QString *error = nullptr);
    QSqlDatabase db() const;
    QString databasePath() const;

private:
    Database() = default;
    bool createSchema(QString *error);
    bool seedAdmin(QString *error);

    QString m_path;
};
