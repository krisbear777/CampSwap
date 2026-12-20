#include "adminmanager.h"
#include "database.h"
#include "models.h"
#include "utils.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

QVariantList AdminManager::listUsers(const QString &keyword) const
{
    QVariantList list;
    const QString trimmed = keyword.trimmed();

    QString sql = QStringLiteral(
        "SELECT u.student_id, u.name, u.contact, u.role, u.banned, u.created_at, "
        "(SELECT COUNT(*) FROM products p WHERE p.seller_id = u.student_id) AS product_count, "
        "(SELECT COUNT(*) FROM products p WHERE p.seller_id = u.student_id AND p.status = 1) "
        "AS onsale_count "
        "FROM users u WHERE u.role = 0");
    if (!trimmed.isEmpty())
        sql += QStringLiteral(" AND (u.student_id LIKE ? OR u.name LIKE ?)");
    sql += QStringLiteral(" ORDER BY u.created_at DESC, u.student_id ASC");

    QSqlQuery query(Database::instance().db());
    query.prepare(sql);
    if (!trimmed.isEmpty()) {
        const QString likeValue = QStringLiteral("%") + trimmed + QStringLiteral("%");
        query.addBindValue(likeValue);
        query.addBindValue(likeValue);
    }
    if (!query.exec())
        return list;

    while (query.next()) {
        QVariantMap map;
        map.insert(QStringLiteral("studentId"), query.value(0).toString());
        map.insert(QStringLiteral("name"), query.value(1).toString());
        map.insert(QStringLiteral("contact"), query.value(2).toString());
        map.insert(QStringLiteral("role"), query.value(3).toInt());
        const bool banned = query.value(4).toInt() != 0;
        map.insert(QStringLiteral("banned"), banned);
        map.insert(QStringLiteral("bannedText"),
                   banned ? QStringLiteral("已封禁") : QStringLiteral("正常"));
        map.insert(QStringLiteral("createdAt"),
                   Utils::formatDateTime(query.value(5).toLongLong()));
        map.insert(QStringLiteral("productCount"), query.value(6).toInt());
        map.insert(QStringLiteral("onSaleCount"), query.value(7).toInt());
        list.append(map);
    }
    return list;
}

bool AdminManager::setUserBanned(const QString &studentId, bool banned, QString *error)
{
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral("SELECT role FROM users WHERE student_id = ?"));
    query.addBindValue(studentId);
    if (!query.exec() || !query.next()) {
        if (error)
            *error = QStringLiteral("用户不存在");
        return false;
    }
    if (query.value(0).toInt() == 1) {
        if (error)
            *error = QStringLiteral("管理员账号不能被封禁");
        return false;
    }

    QSqlQuery update(Database::instance().db());
    update.prepare(QStringLiteral(
        "UPDATE users SET banned = ?, failed_attempts = 0, lock_until = 0 "
        "WHERE student_id = ?"));
    update.addBindValue(banned ? 1 : 0);
    update.addBindValue(studentId);
    if (!update.exec()) {
        if (error)
            *error = QStringLiteral("操作失败：%1").arg(update.lastError().text());
        return false;
    }

    if (banned) {
        QSqlQuery unlist(Database::instance().db());
        unlist.prepare(QStringLiteral(
            "UPDATE products SET status = ?, updated_at = ? "
            "WHERE seller_id = ? AND status = ?"));
        unlist.addBindValue(ProductStatus::Unlisted);
        unlist.addBindValue(Utils::nowSeconds());
        unlist.addBindValue(studentId);
        unlist.addBindValue(ProductStatus::OnSale);
        unlist.exec();
    }
    return true;
}

QVariantMap AdminManager::statistics() const
{
    QVariantMap stats;
    auto scalar = [](const QString &sql) {
        QSqlQuery query(Database::instance().db());
        if (!query.exec(sql) || !query.next())
            return 0;
        return query.value(0).toInt();
    };

    stats.insert(QStringLiteral("userCount"),
                 scalar(QStringLiteral("SELECT COUNT(*) FROM users WHERE role = 0")));
    stats.insert(QStringLiteral("bannedCount"),
                 scalar(QStringLiteral("SELECT COUNT(*) FROM users WHERE role = 0 AND banned = 1")));
    stats.insert(QStringLiteral("productCount"),
                 scalar(QStringLiteral("SELECT COUNT(*) FROM products")));
    stats.insert(QStringLiteral("onSaleCount"),
                 scalar(QStringLiteral("SELECT COUNT(*) FROM products WHERE status = 1")));
    stats.insert(QStringLiteral("pendingCount"),
                 scalar(QStringLiteral("SELECT COUNT(*) FROM products WHERE status = 0")));
    stats.insert(QStringLiteral("tradingCount"),
                 scalar(QStringLiteral("SELECT COUNT(*) FROM products WHERE status = 3")));
    stats.insert(QStringLiteral("soldCount"),
                 scalar(QStringLiteral("SELECT COUNT(*) FROM products WHERE status = 4")));
    stats.insert(QStringLiteral("completedOrders"),
                 scalar(QStringLiteral("SELECT COUNT(*) FROM orders WHERE status = 1")));
    stats.insert(QStringLiteral("ongoingOrders"),
                 scalar(QStringLiteral("SELECT COUNT(*) FROM orders WHERE status = 0")));
    return stats;
}
