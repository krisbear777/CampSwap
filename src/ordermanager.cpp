#include "ordermanager.h"
#include "database.h"
#include "messagemanager.h"
#include "models.h"
#include "utils.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

bool OrderManager::createOrder(int productId, const QString &buyerId, QString *error)
{
    QSqlQuery product(Database::instance().db());
    product.prepare(QStringLiteral(
        "SELECT seller_id, status FROM products WHERE id = ?"));
    product.addBindValue(productId);
    if (!product.exec() || !product.next()) {
        if (error)
            *error = QStringLiteral("商品不存在");
        return false;
    }

    const QString sellerId = product.value(0).toString();
    const int productStatus = product.value(1).toInt();
    if (sellerId == buyerId) {
        if (error)
            *error = QStringLiteral("不能购买自己发布的商品");
        return false;
    }
    if (productStatus != ProductStatus::OnSale) {
        if (error)
            *error = QStringLiteral("该商品当前不可交易");
        return false;
    }

    QSqlDatabase database = Database::instance().db();
    if (!database.transaction()) {
        if (error)
            *error = QStringLiteral("订单创建失败，请稍后重试");
        return false;
    }

    const qint64 now = Utils::nowSeconds();
    QSqlQuery insert(database);
    insert.prepare(QStringLiteral(
        "INSERT INTO orders(product_id, buyer_id, seller_id, status, created_at, completed_at) "
        "VALUES(?, ?, ?, ?, ?, 0)"));
    insert.addBindValue(productId);
    insert.addBindValue(buyerId);
    insert.addBindValue(sellerId);
    insert.addBindValue(OrderStatus::Ongoing);
    insert.addBindValue(now);
    if (!insert.exec()) {
        database.rollback();
        if (error)
            *error = QStringLiteral("订单创建失败：%1").arg(insert.lastError().text());
        return false;
    }

    QSqlQuery update(database);
    update.prepare(QStringLiteral(
        "UPDATE products SET status = ?, updated_at = ? WHERE id = ? AND status = ?"));
    update.addBindValue(ProductStatus::Trading);
    update.addBindValue(now);
    update.addBindValue(productId);
    update.addBindValue(ProductStatus::OnSale);
    if (!update.exec() || update.numRowsAffected() == 0) {
        database.rollback();
        if (error)
            *error = QStringLiteral("商品状态已变化，请刷新后重试");
        return false;
    }

    if (!database.commit()) {
        database.rollback();
        if (error)
            *error = QStringLiteral("订单创建失败，请稍后重试");
        return false;
    }
    MessageManager().setContext(buyerId, sellerId, productId);
    return true;
}

bool OrderManager::completeOrder(int orderId, const QString &buyerId, QString *error)
{
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "SELECT buyer_id, status, product_id FROM orders WHERE id = ?"));
    query.addBindValue(orderId);
    if (!query.exec() || !query.next()) {
        if (error)
            *error = QStringLiteral("订单不存在");
        return false;
    }

    if (query.value(0).toString() != buyerId) {
        if (error)
            *error = QStringLiteral("仅买家可确认完成交易");
        return false;
    }
    if (query.value(1).toInt() != OrderStatus::Ongoing) {
        if (error)
            *error = QStringLiteral("该订单已结束");
        return false;
    }
    const int productId = query.value(2).toInt();

    QSqlDatabase database = Database::instance().db();
    if (!database.transaction()) {
        if (error)
            *error = QStringLiteral("操作失败，请稍后重试");
        return false;
    }

    const qint64 now = Utils::nowSeconds();
    QSqlQuery orderUpdate(database);
    orderUpdate.prepare(QStringLiteral(
        "UPDATE orders SET status = ?, completed_at = ? WHERE id = ? AND status = ?"));
    orderUpdate.addBindValue(OrderStatus::Completed);
    orderUpdate.addBindValue(now);
    orderUpdate.addBindValue(orderId);
    orderUpdate.addBindValue(OrderStatus::Ongoing);
    if (!orderUpdate.exec() || orderUpdate.numRowsAffected() == 0) {
        database.rollback();
        if (error)
            *error = QStringLiteral("订单状态已变化，请刷新后重试");
        return false;
    }

    QSqlQuery productUpdate(database);
    productUpdate.prepare(QStringLiteral(
        "UPDATE products SET status = ?, updated_at = ? WHERE id = ? AND status = ?"));
    productUpdate.addBindValue(ProductStatus::Sold);
    productUpdate.addBindValue(now);
    productUpdate.addBindValue(productId);
    productUpdate.addBindValue(ProductStatus::Trading);
    if (!productUpdate.exec() || productUpdate.numRowsAffected() == 0) {
        database.rollback();
        if (error)
            *error = QStringLiteral("商品状态异常，请联系管理员");
        return false;
    }

    if (!database.commit()) {
        database.rollback();
        if (error)
            *error = QStringLiteral("操作失败，请稍后重试");
        return false;
    }
    return true;
}

bool OrderManager::cancelOrder(int orderId, const QString &userId, QString *error)
{
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "SELECT buyer_id, seller_id, status, product_id FROM orders WHERE id = ?"));
    query.addBindValue(orderId);
    if (!query.exec() || !query.next()) {
        if (error)
            *error = QStringLiteral("订单不存在");
        return false;
    }

    const QString buyerId = query.value(0).toString();
    const QString sellerId = query.value(1).toString();
    if (userId != buyerId && userId != sellerId) {
        if (error)
            *error = QStringLiteral("无权操作该订单");
        return false;
    }
    if (query.value(2).toInt() != OrderStatus::Ongoing) {
        if (error)
            *error = QStringLiteral("该订单已结束");
        return false;
    }
    const int productId = query.value(3).toInt();

    QSqlDatabase database = Database::instance().db();
    if (!database.transaction()) {
        if (error)
            *error = QStringLiteral("操作失败，请稍后重试");
        return false;
    }

    QSqlQuery orderUpdate(database);
    orderUpdate.prepare(QStringLiteral(
        "UPDATE orders SET status = ? WHERE id = ? AND status = ?"));
    orderUpdate.addBindValue(OrderStatus::Cancelled);
    orderUpdate.addBindValue(orderId);
    orderUpdate.addBindValue(OrderStatus::Ongoing);
    if (!orderUpdate.exec() || orderUpdate.numRowsAffected() == 0) {
        database.rollback();
        if (error)
            *error = QStringLiteral("订单状态已变化，请刷新后重试");
        return false;
    }

    QSqlQuery productUpdate(database);
    productUpdate.prepare(QStringLiteral(
        "UPDATE products SET status = ?, updated_at = ? WHERE id = ? AND status = ?"));
    productUpdate.addBindValue(ProductStatus::OnSale);
    productUpdate.addBindValue(Utils::nowSeconds());
    productUpdate.addBindValue(productId);
    productUpdate.addBindValue(ProductStatus::Trading);
    productUpdate.exec();

    if (!database.commit()) {
        database.rollback();
        if (error)
            *error = QStringLiteral("操作失败，请稍后重试");
        return false;
    }
    return true;
}

bool OrderManager::deleteOrder(int orderId, const QString &userId, QString *error)
{
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO deleted_orders(user_id, order_id) "
        "SELECT :user, id FROM orders WHERE id = :id "
        "AND (buyer_id = :user OR seller_id = :user) AND status IN (:completed, :cancelled)"));
    query.bindValue(QStringLiteral(":user"), userId);
    query.bindValue(QStringLiteral(":id"), orderId);
    query.bindValue(QStringLiteral(":completed"), OrderStatus::Completed);
    query.bindValue(QStringLiteral(":cancelled"), OrderStatus::Cancelled);
    if (!query.exec() || query.numRowsAffected() == 0) {
        if (error)
            *error = QStringLiteral("删除失败，请确认订单未被删除且是本人已完成或已取消的订单");
        return false;
    }
    return true;
}

QVariantList OrderManager::listForUser(const QString &userId) const
{
    QVariantList list;
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral(
        "SELECT o.id, o.product_id, o.buyer_id, o.seller_id, o.status, o.created_at, "
        "o.completed_at, p.title, p.price, p.image_path, p.category, "
        "bu.name AS buyer_name, bu.contact AS buyer_contact, "
        "su.name AS seller_name, su.contact AS seller_contact "
        "FROM orders o "
        "JOIN products p ON p.id = o.product_id "
        "JOIN users bu ON bu.student_id = o.buyer_id "
        "JOIN users su ON su.student_id = o.seller_id "
        "WHERE (o.buyer_id = :user OR o.seller_id = :user) "
        "AND NOT EXISTS (SELECT 1 FROM deleted_orders d "
        "                WHERE d.user_id = :user AND d.order_id = o.id) "
        "ORDER BY o.created_at DESC, o.id DESC"));
    query.bindValue(QStringLiteral(":user"), userId);
    if (!query.exec())
        return list;

    while (query.next()) {
        QVariantMap map;
        const int orderId = query.value(0).toInt();
        const int productId = query.value(1).toInt();
        const QString buyerId = query.value(2).toString();
        const QString sellerId = query.value(3).toString();
        const int status = query.value(4).toInt();
        const double price = query.value(8).toDouble();
        const bool isBuyer = buyerId == userId;
        const bool ongoing = status == OrderStatus::Ongoing;

        map.insert(QStringLiteral("orderId"), orderId);
        map.insert(QStringLiteral("productId"), productId);
        map.insert(QStringLiteral("buyerId"), buyerId);
        map.insert(QStringLiteral("sellerId"), sellerId);
        map.insert(QStringLiteral("status"), status);
        map.insert(QStringLiteral("statusText"), Utils::orderStatusText(status));
        map.insert(QStringLiteral("createdAt"),
                   Utils::formatDateTime(query.value(5).toLongLong()));
        map.insert(QStringLiteral("completedAt"),
                   Utils::formatDateTime(query.value(6).toLongLong()));
        map.insert(QStringLiteral("title"), query.value(7).toString());
        map.insert(QStringLiteral("price"), price);
        map.insert(QStringLiteral("priceText"), Utils::formatPrice(price));
        const QString imagePath =
            Utils::resolveStoredImagePath(query.value(9).toString());
        map.insert(QStringLiteral("imagePath"), imagePath);
        map.insert(QStringLiteral("imageUrl"), Utils::toFileUrl(imagePath));
        map.insert(QStringLiteral("thumbUrl"),
                   imagePath.isEmpty()
                       ? QString()
                       : Utils::toFileUrl(Utils::thumbnailPathForImage(imagePath)));
        map.insert(QStringLiteral("category"), query.value(10).toString());
        map.insert(QStringLiteral("buyerName"), query.value(11).toString());
        map.insert(QStringLiteral("buyerContact"), query.value(12).toString());
        map.insert(QStringLiteral("sellerName"), query.value(13).toString());
        map.insert(QStringLiteral("sellerContact"), query.value(14).toString());
        map.insert(QStringLiteral("role"), isBuyer ? QStringLiteral("buyer")
                                                   : QStringLiteral("seller"));
        map.insert(QStringLiteral("roleText"), isBuyer ? QStringLiteral("买家")
                                                       : QStringLiteral("卖家"));
        map.insert(QStringLiteral("counterpartName"),
                   isBuyer ? query.value(13).toString() : query.value(11).toString());
        map.insert(QStringLiteral("counterpartContact"),
                   isBuyer ? query.value(14).toString() : query.value(12).toString());
        map.insert(QStringLiteral("canComplete"), isBuyer && ongoing);
        map.insert(QStringLiteral("canCancel"), ongoing);
        map.insert(QStringLiteral("canDelete"),
                   status == OrderStatus::Completed || status == OrderStatus::Cancelled);
        list.append(map);
    }
    return list;
}

int OrderManager::countByStatus(int status) const
{
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM orders WHERE status = ?"));
    query.addBindValue(status);
    if (!query.exec() || !query.next())
        return 0;
    return query.value(0).toInt();
}
