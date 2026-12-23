#include "messagemanager.h"
#include "database.h"
#include "utils.h"

#include <QDateTime>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {

void normalizePair(const QString &userA, const QString &userB, QString *a, QString *b)
{
    if (userA <= userB) {
        *a = userA;
        *b = userB;
    } else {
        *a = userB;
        *b = userA;
    }
}

QString formatMessageTime(qint64 seconds)
{
    if (seconds <= 0)
        return QStringLiteral("-");
    const QDateTime dateTime = QDateTime::fromSecsSinceEpoch(seconds);
    const QDate today = QDate::currentDate();
    if (dateTime.date() == today)
        return dateTime.toString(QStringLiteral("HH:mm"));
    if (dateTime.date().year() == today.year())
        return dateTime.toString(QStringLiteral("MM-dd HH:mm"));
    return dateTime.toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

}

bool MessageManager::sendMessage(const QString &senderId,
                                 const QString &receiverId,
                                 const QString &content,
                                 const QString &clientId,
                                 int *messageId,
                                 QString *error)
{
    const QString text = content.trimmed();
    if (text.isEmpty()) {
        if (error)
            *error = QStringLiteral("请输入消息内容");
        return false;
    }
    if (text.size() > 2000) {
        if (error)
            *error = QStringLiteral("消息内容不能超过 2000 个字符");
        return false;
    }
    if (receiverId.trimmed().isEmpty() || receiverId == senderId) {
        if (error)
            *error = QStringLiteral("不能给自己发送私信");
        return false;
    }

    QSqlQuery recipient(Database::instance().db());
    recipient.prepare(QStringLiteral(
        "SELECT role, banned FROM users WHERE student_id = ?"));
    recipient.addBindValue(receiverId);
    if (!recipient.exec() || !recipient.next()
        || recipient.value(0).toInt() != 0) {
        if (error)
            *error = QStringLiteral("对方用户不存在");
        return false;
    }
    if (recipient.value(1).toInt() != 0) {
        if (error)
            *error = QStringLiteral("对方账号已被封禁，无法接收私信");
        return false;
    }

    const QString trimmedClientId = clientId.trimmed();
    if (!trimmedClientId.isEmpty()) {
        QSqlQuery existing(Database::instance().db());
        existing.prepare(QStringLiteral(
            "SELECT id FROM messages WHERE sender_id = ? AND client_id = ? LIMIT 1"));
        existing.addBindValue(senderId);
        existing.addBindValue(trimmedClientId);
        if (existing.exec() && existing.next()) {
            if (messageId)
                *messageId = existing.value(0).toInt();
            return true;
        }
    }

    QSqlQuery insert(Database::instance().db());
    insert.prepare(QStringLiteral(
        "INSERT INTO messages(sender_id, receiver_id, content, client_id, created_at, read_at) "
        "VALUES(?, ?, ?, ?, ?, 0)"));
    insert.addBindValue(senderId);
    insert.addBindValue(receiverId);
    insert.addBindValue(text);
    insert.addBindValue(trimmedClientId);
    insert.addBindValue(Utils::nowSeconds());
    if (!insert.exec()) {
        if (error)
            *error = QStringLiteral("消息发送失败：%1").arg(insert.lastError().text());
        return false;
    }
    if (messageId)
        *messageId = insert.lastInsertId().toInt();
    return true;
}

bool MessageManager::deleteMessage(const QString &userId, int messageId, QString *error)
{
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO deleted_messages(user_id, message_id) "
        "SELECT :user, id FROM messages WHERE id = :id "
        "AND (sender_id = :user OR receiver_id = :user)"));
    query.bindValue(QStringLiteral(":user"), userId);
    query.bindValue(QStringLiteral(":id"), messageId);
    if (!query.exec() || query.numRowsAffected() == 0) {
        if (error)
            *error = QStringLiteral("删除失败，私信不存在或无权删除");
        return false;
    }
    return true;
}

bool MessageManager::deleteConversation(const QString &userId, const QString &peerId,
                                        int throughId, QString *error)
{
    // Keep messages that arrived while the confirmation dialog was open.
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO deleted_messages(user_id, message_id) "
        "SELECT :user, id FROM messages WHERE id <= :throughId "
        "AND ((sender_id = :user AND receiver_id = :peer) "
        "  OR (sender_id = :peer AND receiver_id = :user))"));
    query.bindValue(QStringLiteral(":user"), userId);
    query.bindValue(QStringLiteral(":peer"), peerId);
    query.bindValue(QStringLiteral(":throughId"), throughId);
    if (!query.exec() || query.numRowsAffected() == 0) {
        if (error)
            *error = QStringLiteral("删除失败，会话不存在或已删除");
        return false;
    }
    return true;
}

QVariantList MessageManager::conversations(const QString &userId) const
{
    QVariantList list;
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "WITH peers AS ("
        "  SELECT CASE WHEN sender_id = :user THEN receiver_id ELSE sender_id END AS peer_id,"
        "         id, sender_id, content, created_at, receiver_id = :user AND read_at = 0 AS unread"
        "  FROM messages m"
        "  WHERE (sender_id = :user OR receiver_id = :user)"
        "    AND NOT EXISTS (SELECT 1 FROM deleted_messages d"
        "                    WHERE d.user_id = :user AND d.message_id = m.id)"
        "), ranked AS ("
        "  SELECT peer_id, id, sender_id, content, created_at,"
        "         SUM(unread) OVER (PARTITION BY peer_id) AS unread_count,"
        "         ROW_NUMBER() OVER (PARTITION BY peer_id ORDER BY id DESC) AS rn"
        "  FROM peers"
        ")"
        " SELECT r.peer_id, u.name, r.content, r.sender_id, r.created_at, r.unread_count, r.id"
        " FROM ranked r JOIN users u ON u.student_id = r.peer_id"
        " WHERE r.rn = 1"
        " ORDER BY r.id DESC"));
    query.bindValue(QStringLiteral(":user"), userId);
    if (!query.exec())
        return list;

    while (query.next()) {
        const QString peerId = query.value(0).toString();
        const qint64 createdAt = query.value(4).toLongLong();
        QVariantMap map;
        map.insert(QStringLiteral("peerId"), peerId);
        map.insert(QStringLiteral("peerName"), query.value(1).toString());
        map.insert(QStringLiteral("lastMessage"), query.value(2).toString());
        map.insert(QStringLiteral("lastFromMe"),
                   query.value(3).toString() == userId);
        map.insert(QStringLiteral("lastTimestamp"), createdAt);
        map.insert(QStringLiteral("lastTime"), formatMessageTime(createdAt));
        map.insert(QStringLiteral("unread"), query.value(5).toInt());
        map.insert(QStringLiteral("lastMessageId"), query.value(6).toInt());

        const QVariantMap context = conversationContext(userId, peerId);
        map.insert(QStringLiteral("contextProductId"),
                   context.value(QStringLiteral("productId")).toInt());
        map.insert(QStringLiteral("contextTitle"),
                   context.value(QStringLiteral("title")).toString());
        map.insert(QStringLiteral("contextPriceText"),
                   context.value(QStringLiteral("priceText")).toString());
        map.insert(QStringLiteral("contextStatusText"),
                   context.value(QStringLiteral("statusText")).toString());
        map.insert(QStringLiteral("contextSellerId"),
                   context.value(QStringLiteral("sellerId")).toString());
        list.append(map);
    }
    return list;
}

QVariantList MessageManager::messages(const QString &userId,
                                      const QString &peerId,
                                      int afterId) const
{
    QVariantList list;
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "SELECT id, sender_id, receiver_id, content, created_at, read_at FROM ("
        "  SELECT id, sender_id, receiver_id, content, created_at, read_at"
        "  FROM messages m"
        "  WHERE ((sender_id = :user AND receiver_id = :peer)"
        "      OR (sender_id = :peer AND receiver_id = :user))"
        "    AND id > :afterId"
        "    AND NOT EXISTS (SELECT 1 FROM deleted_messages d"
        "                    WHERE d.user_id = :user AND d.message_id = m.id)"
        "  ORDER BY id DESC LIMIT 200"
        ") ORDER BY id ASC"));
    query.bindValue(QStringLiteral(":user"), userId);
    query.bindValue(QStringLiteral(":peer"), peerId);
    query.bindValue(QStringLiteral(":afterId"), qMax(0, afterId));
    if (!query.exec())
        return list;

    while (query.next()) {
        const qint64 createdAt = query.value(4).toLongLong();
        const QString senderId = query.value(1).toString();
        QVariantMap map;
        map.insert(QStringLiteral("id"), query.value(0).toInt());
        map.insert(QStringLiteral("senderId"), senderId);
        map.insert(QStringLiteral("receiverId"), query.value(2).toString());
        map.insert(QStringLiteral("content"), query.value(3).toString());
        map.insert(QStringLiteral("timestamp"), createdAt);
        map.insert(QStringLiteral("createdAt"), Utils::formatDateTime(createdAt));
        map.insert(QStringLiteral("timeText"), formatMessageTime(createdAt));
        map.insert(QStringLiteral("isMine"), senderId == userId);
        map.insert(QStringLiteral("read"), query.value(5).toLongLong() > 0);
        list.append(map);
    }
    return list;
}

int MessageManager::markRead(const QString &userId, const QString &peerId)
{
    if (peerId.isEmpty())
        return 0;
    QSqlQuery update(Database::instance().db());
    update.prepare(QStringLiteral(
        "UPDATE messages SET read_at = ? "
        "WHERE receiver_id = ? AND sender_id = ? AND read_at = 0 "
        "AND NOT EXISTS (SELECT 1 FROM deleted_messages d "
        "                WHERE d.user_id = messages.receiver_id AND d.message_id = messages.id)"));
    update.addBindValue(Utils::nowSeconds());
    update.addBindValue(userId);
    update.addBindValue(peerId);
    if (!update.exec())
        return 0;
    return update.numRowsAffected();
}

int MessageManager::unreadCount(const QString &userId) const
{
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM messages m WHERE receiver_id = ? AND read_at = 0 "
        "AND NOT EXISTS (SELECT 1 FROM deleted_messages d "
        "                WHERE d.user_id = m.receiver_id AND d.message_id = m.id)"));
    query.addBindValue(userId);
    if (!query.exec() || !query.next())
        return 0;
    return query.value(0).toInt();
}

QVariantMap MessageManager::peerInfo(const QString &viewerId,
                                     const QString &peerId) const
{
    Q_UNUSED(viewerId);
    QVariantMap map;
    if (peerId.trimmed().isEmpty())
        return map;
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "SELECT student_id, name FROM users WHERE student_id = ? AND role = 0"));
    query.addBindValue(peerId);
    if (!query.exec() || !query.next())
        return map;
    map.insert(QStringLiteral("studentId"), query.value(0).toString());
    map.insert(QStringLiteral("name"), query.value(1).toString());
    return map;
}

bool MessageManager::setContext(const QString &userA,
                                const QString &userB,
                                int productId)
{
    if (productId <= 0 || userA.isEmpty() || userB.isEmpty() || userA == userB)
        return false;
    QString a;
    QString b;
    normalizePair(userA, userB, &a, &b);

    QSqlQuery product(Database::instance().db());
    product.prepare(QStringLiteral("SELECT seller_id FROM products WHERE id = ?"));
    product.addBindValue(productId);
    if (!product.exec() || !product.next())
        return false;
    const QString sellerId = product.value(0).toString();
    if (sellerId != a && sellerId != b)
        return false;

    QSqlQuery upsert(Database::instance().db());
    upsert.prepare(QStringLiteral(
        "INSERT INTO conversation_contexts(user_a, user_b, product_id, updated_at) "
        "VALUES(?, ?, ?, ?) "
        "ON CONFLICT(user_a, user_b) DO UPDATE SET "
        "product_id = excluded.product_id, updated_at = excluded.updated_at"));
    upsert.addBindValue(a);
    upsert.addBindValue(b);
    upsert.addBindValue(productId);
    upsert.addBindValue(Utils::nowSeconds());
    return upsert.exec();
}

QVariantMap MessageManager::conversationContext(const QString &userId,
                                                const QString &peerId) const
{
    QVariantMap map;
    if (userId.isEmpty() || peerId.isEmpty() || userId == peerId)
        return map;
    QString a;
    QString b;
    normalizePair(userId, peerId, &a, &b);

    auto fillProduct = [&map](const QSqlQuery &productQuery) {
        const int productId = productQuery.value(0).toInt();
        const double price = productQuery.value(2).toDouble();
        const int status = productQuery.value(3).toInt();
        map.insert(QStringLiteral("productId"), productId);
        map.insert(QStringLiteral("title"), productQuery.value(1).toString());
        map.insert(QStringLiteral("price"), price);
        map.insert(QStringLiteral("priceText"), Utils::formatPrice(price));
        map.insert(QStringLiteral("status"), status);
        map.insert(QStringLiteral("statusText"), Utils::productStatusText(status));
        map.insert(QStringLiteral("sellerId"), productQuery.value(4).toString());
    };

    QSqlQuery context(Database::instance().db());
    context.prepare(QStringLiteral(
        "SELECT p.id, p.title, p.price, p.status, p.seller_id "
        "FROM conversation_contexts c "
        "JOIN products p ON p.id = c.product_id "
        "WHERE c.user_a = ? AND c.user_b = ?"));
    context.addBindValue(a);
    context.addBindValue(b);
    if (context.exec() && context.next()) {
        fillProduct(context);
        return map;
    }

    QSqlQuery order(Database::instance().db());
    order.prepare(QStringLiteral(
        "SELECT p.id, p.title, p.price, p.status, p.seller_id "
        "FROM orders o JOIN products p ON p.id = o.product_id "
        "WHERE (o.buyer_id = ? AND o.seller_id = ?) "
        "   OR (o.buyer_id = ? AND o.seller_id = ?) "
        "ORDER BY o.created_at DESC, o.id DESC LIMIT 1"));
    order.addBindValue(userId);
    order.addBindValue(peerId);
    order.addBindValue(peerId);
    order.addBindValue(userId);
    if (order.exec() && order.next())
        fillProduct(order);
    return map;
}
