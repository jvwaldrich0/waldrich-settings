// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QRectF>

// Where the screens are. After each of these they touch each other, none lies over another, and the first corner is at 0,0:
// the mouse gets everywhere, and KWin takes it as it is.
namespace Layout
{
QList<QRectF> moved(QList<QRectF> all, int which, QPointF to); // to the closest place that is allowed
QList<QRectF> resized(QList<QRectF> all, int which, QSizeF size); // what is right of it and below goes along
QList<QRectF> stepped(QList<QRectF> all, int which, int dx, int dy); // to the next place in that direction, for the keyboard
QList<QRectF> tidied(QList<QRectF> all, int anchor = 0); // the one of the anchor stays, and what touches already stays with it
}
