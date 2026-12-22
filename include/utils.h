#pragma once

#include <QString>
#include <QStringList>

namespace Utils {

inline constexpr quint16 kDiscoveryPort = 45458;

QStringList categories();
QStringList sortOptions();

QString nonNullText(const QString &value);
QString generateSalt();
QString hashPassword(const QString &password, const QString &salt);

qint64 nowSeconds();
QString formatDateTime(qint64 seconds);
QString formatPrice(double price);
QString productStatusText(int status);
QString orderStatusText(int status);

QString dataDir();
void setDataDir(const QString &path);
QString imagesDir();
bool ensureDataDirs(QString *error = nullptr);

QString toFileUrl(const QString &path);
QString fromFileUrl(const QString &path);
QString resolveStoredImagePath(const QString &path);
QString imageStoredName(const QString &path);
QString thumbnailPathForImage(const QString &imagePath);
QString ensureThumbnail(const QString &imagePath, QString *error = nullptr);

bool compressImage(const QString &sourcePath,
                   const QString &destDir,
                   QString *storedPath,
                   qint64 *originalSize,
                   qint64 *storedSize,
                   QString *error);

void removeStoredImage(const QString &path);

}
