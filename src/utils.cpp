#include "utils.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QPainter>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

namespace Utils {

QStringList categories()
{
    return {
        QStringLiteral("教材书籍"),
        QStringLiteral("电子数码"),
        QStringLiteral("生活用品"),
        QStringLiteral("服饰鞋包"),
        QStringLiteral("运动户外"),
        QStringLiteral("其他")
    };
}

QStringList sortOptions()
{
    return {
        QStringLiteral("最新发布"),
        QStringLiteral("价格从低到高"),
        QStringLiteral("价格从高到低")
    };
}

QString nonNullText(const QString &value)
{
    return value.isNull() ? QStringLiteral("") : value;
}

QString generateSalt()
{
    QByteArray bytes(16, Qt::Uninitialized);
    QRandomGenerator *generator = QRandomGenerator::system();
    for (int i = 0; i < bytes.size(); ++i)
        bytes[i] = static_cast<char>(generator->bounded(256));
    return QString::fromLatin1(bytes.toHex());
}

QString hashPassword(const QString &password, const QString &salt)
{
    QByteArray data = (salt + password).toUtf8();
    const QByteArray saltBytes = salt.toUtf8();
    for (int i = 0; i < 2048; ++i) {
        QCryptographicHash hasher(QCryptographicHash::Sha256);
        hasher.addData(data);
        hasher.addData(saltBytes);
        data = hasher.result();
    }
    return QString::fromLatin1(data.toHex());
}

qint64 nowSeconds()
{
    return QDateTime::currentSecsSinceEpoch();
}

QString formatDateTime(qint64 seconds)
{
    if (seconds <= 0)
        return QStringLiteral("-");
    return QDateTime::fromSecsSinceEpoch(seconds).toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

QString formatPrice(double price)
{
    return QStringLiteral("￥%1").arg(price, 0, 'f', 2);
}

QString productStatusText(int status)
{
    switch (status) {
    case 0:
        return QStringLiteral("待审核");
    case 1:
        return QStringLiteral("在售");
    case 2:
        return QStringLiteral("已驳回");
    case 3:
        return QStringLiteral("交易中");
    case 4:
        return QStringLiteral("已售出");
    case 5:
        return QStringLiteral("已下架");
    default:
        return QStringLiteral("未知");
    }
}

QString orderStatusText(int status)
{
    switch (status) {
    case 0:
        return QStringLiteral("进行中");
    case 1:
        return QStringLiteral("已完成");
    case 2:
        return QStringLiteral("已取消");
    default:
        return QStringLiteral("未知");
    }
}

QString dataDir()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return path.isEmpty() ? QDir::currentPath() + QStringLiteral("/data") : path;
}

QString imagesDir()
{
    return dataDir() + QStringLiteral("/images");
}

bool ensureDataDirs(QString *error)
{
    QDir dir;
    if (!dir.mkpath(dataDir()) || !dir.mkpath(imagesDir())) {
        if (error)
            *error = QStringLiteral("无法创建数据目录：%1").arg(dataDir());
        return false;
    }
    return true;
}

QString toFileUrl(const QString &path)
{
    if (path.isEmpty())
        return QString();
    return QUrl::fromLocalFile(path).toString();
}

QString fromFileUrl(const QString &path)
{
    if (path.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive))
        return QUrl(path).toLocalFile();
    return path;
}

void removeStoredImage(const QString &path)
{
    if (path.isEmpty())
        return;
    const QString local = fromFileUrl(path);
    if (QFileInfo::exists(local))
        QFile::remove(local);
}

bool compressImage(const QString &sourcePath,
                   const QString &destDir,
                   QString *storedPath,
                   qint64 *originalSize,
                   qint64 *storedSize,
                   QString *error)
{
    const QString localSource = fromFileUrl(sourcePath);
    QFileInfo info(localSource);
    if (!info.exists() || !info.isFile()) {
        if (error)
            *error = QStringLiteral("图片文件不存在");
        return false;
    }

    const qint64 sourceBytes = info.size();
    if (sourceBytes <= 0) {
        if (error)
            *error = QStringLiteral("图片文件为空");
        return false;
    }

    QImageReader reader(localSource);
    reader.setAutoTransform(true);
    QImage image = reader.read();
    if (image.isNull()) {
        if (error)
            *error = QStringLiteral("无法读取图片：%1").arg(reader.errorString());
        return false;
    }

    QDir dir(destDir);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (error)
            *error = QStringLiteral("无法创建图片目录");
        return false;
    }

    const QString destPath = dir.filePath(QUuid::createUuid().toString(QUuid::WithoutBraces)
                                          + QStringLiteral(".jpg"));
    const qint64 targetBytes = qMax<qint64>(1, sourceBytes / 2);

    int quality = 85;
    double scale = 1.0;
    QByteArray best;
    bool stored = false;

    for (int attempt = 0; attempt < 18; ++attempt) {
        QImage frame = image;
        if (scale < 1.0) {
            const QSize size(qMax(1, int(image.width() * scale)),
                             qMax(1, int(image.height() * scale)));
            frame = image.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }

        QImage opaque(frame.size(), QImage::Format_RGB32);
        opaque.fill(Qt::white);
        QPainter painter(&opaque);
        painter.drawImage(0, 0, frame);
        painter.end();

        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        QImageWriter writer(&buffer, "jpg");
        writer.setQuality(quality);
        if (!writer.write(opaque)) {
            if (error)
                *error = QStringLiteral("图片压缩失败：%1").arg(writer.errorString());
            return false;
        }
        buffer.close();

        best = bytes;
        if (bytes.size() <= targetBytes) {
            QFile file(destPath);
            if (!file.open(QIODevice::WriteOnly)) {
                if (error)
                    *error = QStringLiteral("无法保存图片");
                return false;
            }
            file.write(best);
            file.close();
            stored = true;
            break;
        }

        if (quality > 55) {
            quality -= 10;
        } else {
            scale *= 0.8;
        }
        if (scale < 0.05)
            break;
    }

    if (!stored) {
        if (best.isEmpty()) {
            if (error)
                *error = QStringLiteral("图片压缩失败");
            return false;
        }
        QFile file(destPath);
        if (!file.open(QIODevice::WriteOnly)) {
            if (error)
                *error = QStringLiteral("无法保存图片");
            return false;
        }
        file.write(best);
        file.close();
    }

    if (storedPath)
        *storedPath = destPath;
    if (originalSize)
        *originalSize = sourceBytes;
    if (storedSize)
        *storedSize = QFileInfo(destPath).size();
    return true;
}

}
