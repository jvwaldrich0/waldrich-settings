// SPDX-License-Identifier: GPL-3.0-or-later
#include "icons.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QIcon>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

using namespace Qt::StringLiterals;

Icons::Icons()
    : QQuickImageProvider(QQuickImageProvider::Pixmap)
{
}

QPixmap Icons::requestPixmap(const QString &id, QSize *size, const QSize &wanted)
{
    const QString name = QUrl::fromPercentEncoding(id.toLatin1()).section(u'#', 0, 0);
    QIcon icon;
    if (name == QStringLiteral(APP_ID))
        icon = QIcon::fromTheme(name, QIcon(u":/icon.svg"_s));
    else if (!name.contains(u'/') && QIcon::hasThemeIcon(name)) // a name, and never a file
        icon = QIcon::fromTheme(name);
    else
        icon = QIcon::fromTheme(u"preferences-system"_s);
    const QSize place = wanted.isValid() ? wanted : QSize(64, 64);
    QPixmap out = icon.pixmap(place, 1.0);
    if (out.isNull()) { // a theme without anything
        out = QPixmap(place);
        out.fill(Qt::transparent);
    }
    if (size)
        *size = out.size();
    return out;
}

Thumbnails::Thumbnails()
    : QQuickImageProvider(QQuickImageProvider::Image, QQuickImageProvider::ForceAsynchronousImageLoading)
{
}

QImage Thumbnails::requestImage(const QString &id, QSize *size, const QSize &wanted)
{
    QImage out = of(QUrl::fromPercentEncoding(id.section(u'/', 1).toLatin1()));
    if (!out.isNull() && wanted.width() > 0 && wanted.height() > 0) {
        const QImage full = out.scaled(wanted, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        const int radius = id.section(u'/', 0, 0).toInt();
        out = QImage(wanted, QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::transparent);
        QPainter painter(&out);
        painter.setRenderHint(QPainter::Antialiasing);
        QPainterPath shape;
        shape.addRoundedRect(QRectF(QPointF(), wanted), radius, radius);
        QBrush brush(full);
        brush.setTransform(QTransform::fromTranslate((wanted.width() - full.width()) / 2, (wanted.height() - full.height()) / 2));
        painter.setPen(Qt::NoPen);
        painter.setBrush(brush);
        painter.drawPath(shape);
    }
    if (size)
        *size = out.size();
    return out;
}

QImage Thumbnails::of(const QString &path)
{
    constexpr int Side = 512;
    const QFileInfo file(path);
    if (!file.isFile())
        return {};
    const QString uri = QString::fromUtf8(QUrl::fromLocalFile(path).toEncoded()), time = QString::number(file.lastModified().toSecsSinceEpoch());
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/thumbnails/x-large"_L1;
    const QString kept = folder + u'/' + QString::fromLatin1(QCryptographicHash::hash(uri.toUtf8(), QCryptographicHash::Md5).toHex()) + ".png"_L1;
    if (const QImage image(kept); !image.isNull() && image.text(u"Thumb::MTime"_s) == time)
        return image;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    if (const QSize full = reader.size(); full.width() > Side || full.height() > Side)
        reader.setScaledSize(full.scaled(Side, Side, Qt::KeepAspectRatio));
    QImage image = reader.read();
    if (image.isNull())
        return {};
    image.setText(u"Thumb::URI"_s, uri);
    image.setText(u"Thumb::MTime"_s, time);
    image.setText(u"Software"_s, u"waldrich-settings"_s);
    QDir().mkpath(folder);
    if (QSaveFile out(kept); out.open(QIODevice::WriteOnly)) {
        out.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        image.save(&out, "PNG") ? void(out.commit()) : out.cancelWriting();
    }
    return image;
}
