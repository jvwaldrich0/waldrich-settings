// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QQuickImageProvider>

// image://theme/NAME: an icon of the desktop's theme, or nothing if it has none of that name.
// What comes after a # is only there to ask again, when the theme or its colors changed.
class Icons : public QQuickImageProvider
{
public:
    Icons();
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &wanted) override;
};

// image://small/RADIUS/PATH: a picture in small that fills its size, with round corners. It is kept in the folder of thumbnails that every program shares
// (https://specifications.freedesktop.org/thumbnail-spec), because some wallpapers take half a second to read.
class Thumbnails : public QQuickImageProvider
{
public:
    Thumbnails();
    QImage requestImage(const QString &id, QSize *size, const QSize &wanted) override; // in a thread of QML
    static QImage of(const QString &path);
};
