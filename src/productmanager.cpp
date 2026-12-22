#include "productmanager.h"
#include "database.h"
#include "models.h"
#include "utils.h"

#include <QFileInfo>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {

QStringList splitSearchTerms(const QString &keyword)
{
    QStringList terms;
    static const QRegularExpression pattern(QStringLiteral("[\\p{Han}]|[A-Za-z0-9]+"));
    auto iterator = pattern.globalMatch(keyword);
    while (iterator.hasNext()) {
        const QString term = iterator.next().captured(0);
        if (!term.isEmpty())
            terms.append(term);
    }
    terms.removeDuplicates();
    while (terms.size() > 30)
        terms.removeLast();
    return terms;
}

QString productSelect()
{
    return QStringLiteral(
        "SELECT p.id, p.title, p.price, p.category, p.description, p.image_path, "
        "p.original_size, p.stored_size, p.seller_id, p.status, p.reject_reason, "
        "p.created_at, p.updated_at, u.name AS seller_name, u.contact AS seller_contact "
        "FROM products p JOIN users u ON u.student_id = p.seller_id ");
}

QVariantMap productRowToMap(const QSqlQuery &query)
{
    QVariantMap map;
    map.insert(QStringLiteral("id"), query.value(0).toInt());
    map.insert(QStringLiteral("title"), query.value(1).toString());
    const double price = query.value(2).toDouble();
    map.insert(QStringLiteral("price"), price);
    map.insert(QStringLiteral("priceText"), Utils::formatPrice(price));
    map.insert(QStringLiteral("category"), query.value(3).toString());
    map.insert(QStringLiteral("description"), query.value(4).toString());
    const QString imagePath =
        Utils::resolveStoredImagePath(query.value(5).toString());
    map.insert(QStringLiteral("imagePath"), imagePath);
    map.insert(QStringLiteral("imageUrl"), Utils::toFileUrl(imagePath));
    map.insert(QStringLiteral("thumbUrl"),
               imagePath.isEmpty()
                   ? QString()
                   : Utils::toFileUrl(Utils::thumbnailPathForImage(imagePath)));
    map.insert(QStringLiteral("originalSize"), query.value(6).toLongLong());
    map.insert(QStringLiteral("storedSize"), query.value(7).toLongLong());
    map.insert(QStringLiteral("sellerId"), query.value(8).toString());
    const int status = query.value(9).toInt();
    map.insert(QStringLiteral("status"), status);
    map.insert(QStringLiteral("statusText"), Utils::productStatusText(status));
    map.insert(QStringLiteral("rejectReason"), query.value(10).toString());
    map.insert(QStringLiteral("createdAt"),
               Utils::formatDateTime(query.value(11).toLongLong()));
    map.insert(QStringLiteral("updatedAt"),
               Utils::formatDateTime(query.value(12).toLongLong()));
    map.insert(QStringLiteral("sellerName"), query.value(13).toString());
    map.insert(QStringLiteral("sellerContact"), query.value(14).toString());
    return map;
}

bool validateProduct(const QString &title,
                     double price,
                     const QString &category,
                     const QString &description,
                     QString *error)
{
    if (title.trimmed().isEmpty()) {
        if (error)
            *error = QStringLiteral("请填写商品标题");
        return false;
    }
    if (title.trimmed().size() > 60) {
        if (error)
            *error = QStringLiteral("商品标题不能超过 60 个字符");
        return false;
    }
    if (price <= 0.0 || price > 10000000.0) {
        if (error)
            *error = QStringLiteral("请输入有效的商品价格");
        return false;
    }
    if (!Utils::categories().contains(category)) {
        if (error)
            *error = QStringLiteral("请选择商品分类");
        return false;
    }
    if (description.size() > 2000) {
        if (error)
            *error = QStringLiteral("商品描述不能超过 2000 个字符");
        return false;
    }
    return true;
}

bool fetchOwnedProduct(int productId,
                       const QString &sellerId,
                       const QString &sql,
                       int *status,
                       QString *imagePath,
                       QString *error)
{
    QSqlQuery query(Database::instance().db());
    query.prepare(sql);
    query.addBindValue(productId);
    query.addBindValue(sellerId);
    if (!query.exec() || !query.next()) {
        if (error)
            *error = QStringLiteral("商品不存在或无权操作");
        return false;
    }
    if (status)
        *status = query.value(0).toInt();
    if (imagePath)
        *imagePath = query.value(1).toString();
    return true;
}

}

bool ProductManager::addProduct(const QString &sellerId,
                                const QString &title,
                                double price,
                                const QString &category,
                                const QString &description,
                                const QString &imageSource,
                                QString *error)
{
    if (!validateProduct(title, price, category, description, error))
        return false;

    QString storedPath;
    qint64 originalSize = 0;
    qint64 storedSize = 0;
    if (!imageSource.trimmed().isEmpty()) {
        if (!Utils::compressImage(imageSource,
                                  Utils::imagesDir(),
                                  &storedPath,
                                  &originalSize,
                                  &storedSize,
                                  error)) {
            return false;
        }
    }

    const qint64 now = Utils::nowSeconds();
    QSqlQuery insert(Database::instance().db());
    insert.prepare(QStringLiteral(
        "INSERT INTO products(title, price, category, description, image_path, "
        "original_size, stored_size, seller_id, status, reject_reason, created_at, updated_at) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, '', ?, ?)"));
    insert.addBindValue(title.trimmed());
    insert.addBindValue(price);
    insert.addBindValue(category);
    insert.addBindValue(Utils::nonNullText(description.trimmed()));
    insert.addBindValue(Utils::nonNullText(Utils::imageStoredName(storedPath)));
    insert.addBindValue(originalSize);
    insert.addBindValue(storedSize);
    insert.addBindValue(sellerId);
    insert.addBindValue(ProductStatus::Pending);
    insert.addBindValue(now);
    insert.addBindValue(now);

    if (!insert.exec()) {
        Utils::removeStoredImage(storedPath);
        if (error)
            *error = QStringLiteral("发布失败：%1").arg(insert.lastError().text());
        return false;
    }
    return true;
}

bool ProductManager::updateProduct(int productId,
                                   const QString &sellerId,
                                   const QString &title,
                                   double price,
                                   const QString &category,
                                   const QString &description,
                                   const QString &imageSource,
                                   QString *error)
{
    int status = -1;
    QString oldImage;
    if (!fetchOwnedProduct(productId,
                           sellerId,
                           QStringLiteral("SELECT status, image_path FROM products "
                                          "WHERE id = ? AND seller_id = ?"),
                           &status,
                           &oldImage,
                           error)) {
        return false;
    }
    if (status != ProductStatus::Pending
        && status != ProductStatus::Rejected
        && status != ProductStatus::Unlisted) {
        if (error)
            *error = QStringLiteral("当前状态的商品不可编辑");
        return false;
    }
    if (!validateProduct(title, price, category, description, error))
        return false;

    QString storedPath;
    QString imageDbValue = Utils::imageStoredName(oldImage);
    qint64 originalSize = 0;
    qint64 storedSize = 0;
    if (!imageSource.trimmed().isEmpty()) {
        if (!Utils::compressImage(imageSource,
                                  Utils::imagesDir(),
                                  &storedPath,
                                  &originalSize,
                                  &storedSize,
                                  error)) {
            return false;
        }
        imageDbValue = Utils::imageStoredName(storedPath);
    } else if (!oldImage.isEmpty()) {
        const QFileInfo info(Utils::resolveStoredImagePath(oldImage));
        originalSize = info.exists() ? info.size() : 0;
        storedSize = originalSize;
    }

    QSqlQuery update(Database::instance().db());
    update.prepare(QStringLiteral(
        "UPDATE products SET title = ?, price = ?, category = ?, description = ?, "
        "image_path = ?, original_size = ?, stored_size = ?, status = ?, "
        "reject_reason = '', updated_at = ? WHERE id = ? AND seller_id = ?"));
    update.addBindValue(title.trimmed());
    update.addBindValue(price);
    update.addBindValue(category);
    update.addBindValue(Utils::nonNullText(description.trimmed()));
    update.addBindValue(Utils::nonNullText(imageDbValue));
    update.addBindValue(originalSize);
    update.addBindValue(storedSize);
    update.addBindValue(ProductStatus::Pending);
    update.addBindValue(Utils::nowSeconds());
    update.addBindValue(productId);
    update.addBindValue(sellerId);
    if (!update.exec()) {
        if (!storedPath.isEmpty())
            Utils::removeStoredImage(storedPath);
        if (error)
            *error = QStringLiteral("保存失败：%1").arg(update.lastError().text());
        return false;
    }

    if (!storedPath.isEmpty() && !oldImage.isEmpty())
        Utils::removeStoredImage(oldImage);
    return true;
}

bool ProductManager::deleteProduct(int productId, const QString &sellerId, QString *error)
{
    int status = -1;
    QString imagePath;
    if (!fetchOwnedProduct(productId,
                           sellerId,
                           QStringLiteral("SELECT status, image_path FROM products "
                                          "WHERE id = ? AND seller_id = ?"),
                           &status,
                           &imagePath,
                           error)) {
        return false;
    }
    if (status == ProductStatus::Trading || status == ProductStatus::Sold) {
        if (error)
            *error = QStringLiteral("交易中或已售出的商品不能删除");
        return false;
    }

    QSqlQuery orderCount(Database::instance().db());
    orderCount.prepare(QStringLiteral("SELECT COUNT(*) FROM orders WHERE product_id = ?"));
    orderCount.addBindValue(productId);
    if (!orderCount.exec() || !orderCount.next()) {
        if (error)
            *error = QStringLiteral("检查商品交易记录失败");
        return false;
    }
    if (orderCount.value(0).toInt() > 0) {
        if (error)
            *error = QStringLiteral("该商品已有交易记录，不能删除，可选择下架");
        return false;
    }

    QSqlQuery remove(Database::instance().db());
    remove.prepare(QStringLiteral("DELETE FROM products WHERE id = ? AND seller_id = ?"));
    remove.addBindValue(productId);
    remove.addBindValue(sellerId);
    if (!remove.exec()) {
        if (error)
            *error = QStringLiteral("删除失败：%1").arg(remove.lastError().text());
        return false;
    }
    Utils::removeStoredImage(imagePath);
    return true;
}

bool ProductManager::setOffline(int productId, const QString &sellerId, QString *error)
{
    QSqlQuery update(Database::instance().db());
    update.prepare(QStringLiteral(
        "UPDATE products SET status = ?, updated_at = ? "
        "WHERE id = ? AND seller_id = ? AND status = ?"));
    update.addBindValue(ProductStatus::Unlisted);
    update.addBindValue(Utils::nowSeconds());
    update.addBindValue(productId);
    update.addBindValue(sellerId);
    update.addBindValue(ProductStatus::OnSale);
    if (!update.exec() || update.numRowsAffected() == 0) {
        if (error)
            *error = QStringLiteral("仅可下架在售商品");
        return false;
    }
    return true;
}

bool ProductManager::resubmitProduct(int productId, const QString &sellerId, QString *error)
{
    QSqlQuery update(Database::instance().db());
    update.prepare(QStringLiteral(
        "UPDATE products SET status = ?, reject_reason = '', updated_at = ? "
        "WHERE id = ? AND seller_id = ? AND status IN (?, ?)"));
    update.addBindValue(ProductStatus::Pending);
    update.addBindValue(Utils::nowSeconds());
    update.addBindValue(productId);
    update.addBindValue(sellerId);
    update.addBindValue(ProductStatus::Rejected);
    update.addBindValue(ProductStatus::Unlisted);
    if (!update.exec() || update.numRowsAffected() == 0) {
        if (error)
            *error = QStringLiteral("当前商品无法重新提交");
        return false;
    }
    return true;
}

bool ProductManager::approveProduct(int productId, QString *error)
{
    QSqlQuery update(Database::instance().db());
    update.prepare(QStringLiteral(
        "UPDATE products SET status = ?, reject_reason = '', updated_at = ? "
        "WHERE id = ? AND status = ?"));
    update.addBindValue(ProductStatus::OnSale);
    update.addBindValue(Utils::nowSeconds());
    update.addBindValue(productId);
    update.addBindValue(ProductStatus::Pending);
    if (!update.exec() || update.numRowsAffected() == 0) {
        if (error)
            *error = QStringLiteral("该商品已不在待审核状态");
        return false;
    }
    return true;
}

bool ProductManager::rejectProduct(int productId, const QString &reason, QString *error)
{
    const QString trimmedReason = reason.trimmed();
    if (trimmedReason.isEmpty()) {
        if (error)
            *error = QStringLiteral("请填写驳回理由");
        return false;
    }
    if (trimmedReason.size() > 200) {
        if (error)
            *error = QStringLiteral("驳回理由不能超过 200 个字符");
        return false;
    }

    QSqlQuery update(Database::instance().db());
    update.prepare(QStringLiteral(
        "UPDATE products SET status = ?, reject_reason = ?, updated_at = ? "
        "WHERE id = ? AND status = ?"));
    update.addBindValue(ProductStatus::Rejected);
    update.addBindValue(trimmedReason);
    update.addBindValue(Utils::nowSeconds());
    update.addBindValue(productId);
    update.addBindValue(ProductStatus::Pending);
    if (!update.exec() || update.numRowsAffected() == 0) {
        if (error)
            *error = QStringLiteral("该商品已不在待审核状态");
        return false;
    }
    return true;
}

bool ProductManager::unlistAllBySeller(const QString &sellerId)
{
    QSqlQuery update(Database::instance().db());
    update.prepare(QStringLiteral(
        "UPDATE products SET status = ?, updated_at = ? "
        "WHERE seller_id = ? AND status = ?"));
    update.addBindValue(ProductStatus::Unlisted);
    update.addBindValue(Utils::nowSeconds());
    update.addBindValue(sellerId);
    update.addBindValue(ProductStatus::OnSale);
    return update.exec();
}

ProductManager::PageResult ProductManager::listApproved(const QString &keyword,
                                                        const QString &category,
                                                        int sortIndex,
                                                        int page,
                                                        int pageSize) const
{
    PageResult result;
    const QString trimmedKeyword = keyword.trimmed();
    const QStringList terms = splitSearchTerms(trimmedKeyword);
    const bool filterCategory = !category.isEmpty()
                                && category != QStringLiteral("全部分类");

    QString where = QStringLiteral(" WHERE p.status = 1");
    for (int i = 0; i < terms.size(); ++i)
        where += QStringLiteral(" AND (p.title LIKE ? OR p.description LIKE ?)");
    if (filterCategory)
        where += QStringLiteral(" AND p.category = ?");

    QSqlQuery count(Database::instance().db());
    count.prepare(QStringLiteral("SELECT COUNT(*) FROM products p") + where);
    for (const QString &term : terms) {
        const QString likeValue = QStringLiteral("%") + term + QStringLiteral("%");
        count.addBindValue(likeValue);
        count.addBindValue(likeValue);
    }
    if (filterCategory)
        count.addBindValue(category);
    if (!count.exec() || !count.next())
        return result;

    result.total = count.value(0).toInt();
    result.pageCount = qMax(1, (result.total + pageSize - 1) / pageSize);
    result.page = qBound(1, page, result.pageCount);
    if (result.total == 0)
        return result;

    QString orderBy;
    if (sortIndex == 1)
        orderBy = QStringLiteral(" ORDER BY p.price ASC, p.id DESC");
    else if (sortIndex == 2)
        orderBy = QStringLiteral(" ORDER BY p.price DESC, p.id DESC");
    else
        orderBy = QStringLiteral(" ORDER BY p.created_at DESC, p.id DESC");

    QSqlQuery query(Database::instance().db());
    query.prepare(productSelect() + where + orderBy + QStringLiteral(" LIMIT ? OFFSET ?"));
    for (const QString &term : terms) {
        const QString likeValue = QStringLiteral("%") + term + QStringLiteral("%");
        query.addBindValue(likeValue);
        query.addBindValue(likeValue);
    }
    if (filterCategory)
        query.addBindValue(category);
    query.addBindValue(pageSize);
    query.addBindValue((result.page - 1) * pageSize);
    if (!query.exec())
        return result;

    while (query.next())
        result.items.append(productRowToMap(query));
    return result;
}

QVariantList ProductManager::listBySeller(const QString &sellerId) const
{
    QVariantList list;
    QSqlQuery query(Database::instance().db());
    query.prepare(productSelect()
                  + QStringLiteral(" WHERE p.seller_id = ? ORDER BY p.created_at DESC, p.id DESC"));
    query.addBindValue(sellerId);
    if (!query.exec())
        return list;
    while (query.next())
        list.append(productRowToMap(query));
    return list;
}

QVariantList ProductManager::listPending() const
{
    QVariantList list;
    QSqlQuery query(Database::instance().db());
    query.prepare(productSelect()
                  + QStringLiteral(" WHERE p.status = 0 ORDER BY p.created_at ASC, p.id ASC"));
    if (!query.exec())
        return list;
    while (query.next())
        list.append(productRowToMap(query));
    return list;
}

QVariantMap ProductManager::detail(int productId) const
{
    QSqlQuery query(Database::instance().db());
    query.prepare(productSelect() + QStringLiteral(" WHERE p.id = ?"));
    query.addBindValue(productId);
    if (!query.exec() || !query.next())
        return {};
    return productRowToMap(query);
}

int ProductManager::countByStatus(int status) const
{
    QSqlQuery query(Database::instance().db());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM products WHERE status = ?"));
    query.addBindValue(status);
    if (!query.exec() || !query.next())
        return 0;
    return query.value(0).toInt();
}

int ProductManager::countAll() const
{
    QSqlQuery query(Database::instance().db());
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM products")) || !query.next())
        return 0;
    return query.value(0).toInt();
}
