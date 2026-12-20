#include "authmanager.h"
#include "database.h"
#include "models.h"
#include "utils.h"

#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {

QVariantMap userRowToMap(const QSqlQuery &query)
{
    QVariantMap map;
    map.insert(QStringLiteral("studentId"), query.value(0).toString());
    map.insert(QStringLiteral("name"), query.value(1).toString());
    map.insert(QStringLiteral("contact"), query.value(2).toString());
    const int role = query.value(3).toInt();
    map.insert(QStringLiteral("role"), role);
    map.insert(QStringLiteral("isAdmin"), role == 1);
    map.insert(QStringLiteral("roleText"),
               role == 1 ? QStringLiteral("管理员") : QStringLiteral("普通学生"));
    const bool banned = query.value(4).toInt() != 0;
    map.insert(QStringLiteral("banned"), banned);
    map.insert(QStringLiteral("bannedText"),
               banned ? QStringLiteral("已封禁") : QStringLiteral("正常"));
    map.insert(QStringLiteral("createdAt"),
               Utils::formatDateTime(query.value(5).toLongLong()));
    return map;
}

QString selectUserColumns()
{
    return QStringLiteral("student_id, name, contact, role, banned, created_at, "
                          "failed_attempts, lock_until, password_hash, salt");
}

}

AuthManager::Result AuthManager::login(const QString &studentId, const QString &password)
{
    Result result;
    const QString id = studentId.trimmed();
    if (id.isEmpty() || password.isEmpty()) {
        result.message = QStringLiteral("请输入学号和密码");
        return result;
    }

    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral("SELECT %1 FROM users WHERE student_id = ?")
                      .arg(selectUserColumns()));
    query.addBindValue(id);
    if (!query.exec()) {
        result.message = QStringLiteral("登录失败，请稍后重试");
        return result;
    }
    if (!query.next()) {
        result.message = QStringLiteral("学号或密码错误");
        return result;
    }

    User user;
    user.studentId = query.value(QStringLiteral("student_id")).toString();
    user.name = query.value(QStringLiteral("name")).toString();
    user.contact = query.value(QStringLiteral("contact")).toString();
    user.role = query.value(QStringLiteral("role")).toInt();
    user.banned = query.value(QStringLiteral("banned")).toInt() != 0;
    user.createdAt = query.value(QStringLiteral("created_at")).toLongLong();
    user.failedAttempts = query.value(QStringLiteral("failed_attempts")).toInt();
    user.lockUntil = query.value(QStringLiteral("lock_until")).toLongLong();
    user.passwordHash = query.value(QStringLiteral("password_hash")).toString();
    user.salt = query.value(QStringLiteral("salt")).toString();

    const qint64 now = Utils::nowSeconds();
    if (user.lockUntil > now) {
        const int minutes = int((user.lockUntil - now + 59) / 60);
        result.message = QStringLiteral("账号已锁定，请于 %1 分钟后重试").arg(minutes);
        return result;
    }
    if (user.lockUntil > 0 && user.lockUntil <= now) {
        user.lockUntil = 0;
        user.failedAttempts = 0;
        QSqlQuery reset(Database::instance().db());
        reset.prepare(QStringLiteral(
            "UPDATE users SET failed_attempts = 0, lock_until = 0 WHERE student_id = ?"));
        reset.addBindValue(id);
        reset.exec();
    }

    if (user.banned) {
        result.message = QStringLiteral("该账号已被封禁，请联系管理员");
        return result;
    }

    const QString hash = Utils::hashPassword(password, user.salt);
    if (hash != user.passwordHash) {
        const int failed = user.failedAttempts + 1;
        QSqlQuery update(Database::instance().db());
        if (failed >= 3) {
            const qint64 lockUntil = now + 15 * 60;
            update.prepare(QStringLiteral(
                "UPDATE users SET failed_attempts = 0, lock_until = ? WHERE student_id = ?"));
            update.addBindValue(lockUntil);
            update.addBindValue(id);
            update.exec();
            result.message = QStringLiteral("密码连续错误3次，账号已锁定15分钟");
        } else {
            update.prepare(QStringLiteral(
                "UPDATE users SET failed_attempts = ? WHERE student_id = ?"));
            update.addBindValue(failed);
            update.addBindValue(id);
            update.exec();
            result.message = QStringLiteral("学号或密码错误，还可尝试 %1 次").arg(3 - failed);
        }
        return result;
    }

    QSqlQuery update(Database::instance().db());
    update.prepare(QStringLiteral(
        "UPDATE users SET failed_attempts = 0, lock_until = 0 WHERE student_id = ?"));
    update.addBindValue(id);
    update.exec();

    result.ok = true;
    result.message = QStringLiteral("登录成功");
    result.sessionSalt = user.salt;
    result.user = userById(id);
    return result;
}

AuthManager::Result AuthManager::registerUser(const QString &studentId,
                                              const QString &name,
                                              const QString &password,
                                              const QString &confirmPassword,
                                              const QString &contact)
{
    Result result;
    const QString id = studentId.trimmed();
    const QString trimmedName = name.trimmed();
    const QString trimmedContact = contact.trimmed();

    static const QRegularExpression idPattern(QStringLiteral("^[0-9]{6,12}$"));
    if (!idPattern.match(id).hasMatch()) {
        result.message = QStringLiteral("学号需为 6-12 位数字");
        return result;
    }
    if (trimmedName.isEmpty() || trimmedName.size() > 30) {
        result.message = QStringLiteral("请输入有效的姓名");
        return result;
    }
    if (password.size() < 6 || password.size() > 64) {
        result.message = QStringLiteral("密码长度需为 6-64 位");
        return result;
    }
    if (password != confirmPassword) {
        result.message = QStringLiteral("两次输入的密码不一致");
        return result;
    }
    if (trimmedContact.size() > 100) {
        result.message = QStringLiteral("联系方式过长");
        return result;
    }

    QSqlQuery check(Database::instance().db());
    check.prepare(QStringLiteral("SELECT 1 FROM users WHERE student_id = ?"));
    check.addBindValue(id);
    if (check.exec() && check.next()) {
        result.message = QStringLiteral("该学号已注册，请直接登录");
        return result;
    }

    const QString salt = Utils::generateSalt();
    const QString hash = Utils::hashPassword(password, salt);

    QSqlQuery insert(Database::instance().db());
    insert.prepare(QStringLiteral(
        "INSERT INTO users(student_id, name, password_hash, salt, contact, role, "
        "banned, failed_attempts, lock_until, created_at) "
        "VALUES(?, ?, ?, ?, ?, 0, 0, 0, 0, ?)"));
    insert.addBindValue(id);
    insert.addBindValue(trimmedName);
    insert.addBindValue(hash);
    insert.addBindValue(salt);
    insert.addBindValue(Utils::nonNullText(trimmedContact));
    insert.addBindValue(Utils::nowSeconds());
    if (!insert.exec()) {
        result.message = QStringLiteral("注册失败：%1").arg(insert.lastError().text());
        return result;
    }

    result.ok = true;
    result.message = QStringLiteral("注册成功，请使用学号登录");
    return result;
}

bool AuthManager::updateProfile(const QString &studentId,
                                const QString &name,
                                const QString &contact,
                                QString *error)
{
    const QString trimmedName = name.trimmed();
    const QString trimmedContact = contact.trimmed();
    if (trimmedName.isEmpty() || trimmedName.size() > 30) {
        if (error)
            *error = QStringLiteral("请输入有效的姓名");
        return false;
    }
    if (trimmedContact.size() > 100) {
        if (error)
            *error = QStringLiteral("联系方式过长");
        return false;
    }

    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "UPDATE users SET name = ?, contact = ? WHERE student_id = ?"));
    query.addBindValue(trimmedName);
    query.addBindValue(Utils::nonNullText(trimmedContact));
    query.addBindValue(studentId);
    if (!query.exec()) {
        if (error)
            *error = QStringLiteral("保存失败：%1").arg(query.lastError().text());
        return false;
    }
    return true;
}

bool AuthManager::changePassword(const QString &studentId,
                                  const QString &oldPassword,
                                  const QString &newPassword,
                                  const QString &confirmPassword,
                                  QString *error, QString *sessionSalt)
{
    if (newPassword.size() < 6 || newPassword.size() > 64) {
        if (error)
            *error = QStringLiteral("新密码长度需为 6-64 位");
        return false;
    }
    if (newPassword != confirmPassword) {
        if (error)
            *error = QStringLiteral("两次输入的新密码不一致");
        return false;
    }

    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "SELECT password_hash, salt FROM users WHERE student_id = ?"));
    query.addBindValue(studentId);
    if (!query.exec() || !query.next()) {
        if (error)
            *error = QStringLiteral("用户不存在");
        return false;
    }

    const QString oldHash = query.value(0).toString();
    const QString salt = query.value(1).toString();
    if (Utils::hashPassword(oldPassword, salt) != oldHash) {
        if (error)
            *error = QStringLiteral("原密码错误");
        return false;
    }

    const QString newSalt = Utils::generateSalt();
    const QString newHash = Utils::hashPassword(newPassword, newSalt);
    QSqlQuery update(Database::instance().db());
    update.prepare(QStringLiteral(
        "UPDATE users SET password_hash = ?, salt = ?, failed_attempts = 0, "
        "lock_until = 0 WHERE student_id = ? AND salt = ?"));
    update.addBindValue(newHash);
    update.addBindValue(newSalt);
    update.addBindValue(studentId);
    update.addBindValue(salt);
    if (!update.exec() || update.numRowsAffected() != 1) {
        if (error)
            *error = QStringLiteral("修改密码失败，请重新登录后重试");
        return false;
    }
    if (sessionSalt)
        *sessionSalt = newSalt;
    return true;
}

QVariantMap AuthManager::userById(const QString &studentId, const QString &sessionSalt) const
{
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral("SELECT %1 FROM users WHERE student_id = ?")
                      .arg(selectUserColumns()));
    query.addBindValue(studentId);
    if (!query.exec() || !query.next())
        return {};
    if (!sessionSalt.isEmpty() && sessionSalt != query.value(QStringLiteral("salt")).toString())
        return {};
    return userRowToMap(query);
}
