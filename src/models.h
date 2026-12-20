#pragma once

#include <QString>

namespace ProductStatus {
enum Value {
    Pending = 0,
    OnSale = 1,
    Rejected = 2,
    Trading = 3,
    Sold = 4,
    Unlisted = 5
};
}

namespace OrderStatus {
enum Value {
    Ongoing = 0,
    Completed = 1,
    Cancelled = 2
};
}

struct User
{
    QString studentId;
    QString name;
    QString passwordHash;
    QString salt;
    QString contact;
    int role = 0;
    bool banned = false;
    int failedAttempts = 0;
    qint64 lockUntil = 0;
    qint64 createdAt = 0;

    bool isAdmin() const { return role == 1; }
};

struct Product
{
    int productId = 0;
    QString title;
    double price = 0.0;
    QString category;
    QString description;
    QString imagePath;
    qint64 originalSize = 0;
    qint64 storedSize = 0;
    QString sellerId;
    int status = ProductStatus::Pending;
    QString rejectReason;
    qint64 createdAt = 0;
    qint64 updatedAt = 0;
};

struct Order
{
    int orderId = 0;
    int productId = 0;
    QString buyerId;
    QString sellerId;
    int status = OrderStatus::Ongoing;
    qint64 createdAt = 0;
    qint64 completedAt = 0;
};
