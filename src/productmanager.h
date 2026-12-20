#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

class ProductManager
{
public:
    struct PageResult
    {
        QVariantList items;
        int total = 0;
        int page = 1;
        int pageCount = 1;
    };

    bool addProduct(const QString &sellerId,
                    const QString &title,
                    double price,
                    const QString &category,
                    const QString &description,
                    const QString &imageSource,
                    QString *error);

    bool updateProduct(int productId,
                       const QString &sellerId,
                       const QString &title,
                       double price,
                       const QString &category,
                       const QString &description,
                       const QString &imageSource,
                       QString *error);

    bool deleteProduct(int productId, const QString &sellerId, QString *error);
    bool setOffline(int productId, const QString &sellerId, QString *error);
    bool resubmitProduct(int productId, const QString &sellerId, QString *error);

    bool approveProduct(int productId, QString *error);
    bool rejectProduct(int productId, const QString &reason, QString *error);
    bool unlistAllBySeller(const QString &sellerId);

    PageResult listApproved(const QString &keyword,
                            const QString &category,
                            int sortIndex,
                            int page,
                            int pageSize) const;

    QVariantList listBySeller(const QString &sellerId) const;
    QVariantList listPending() const;
    QVariantMap detail(int productId) const;

    int countByStatus(int status) const;
    int countAll() const;
};
