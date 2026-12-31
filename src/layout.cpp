// SPDX-License-Identifier: GPL-3.0-or-later
#include "layout.h"

#include <QLineF>
#include <algorithm>
#include <cmath>

namespace
{
// Sizes of screens with a scale aren't whole, positions are: less than a pixel is nothing
constexpr qreal Hair = 1;

bool over(const QRectF &a, const QRectF &b)
{
    return qMin(a.right(), b.right()) - qMax(a.left(), b.left()) > Hair && qMin(a.bottom(), b.bottom()) - qMax(a.top(), b.top()) > Hair;
}

bool touches(const QRectF &a, const QRectF &b) // along an edge, a corner isn't enough for the mouse
{
    const qreal wide = qMin(a.right(), b.right()) - qMax(a.left(), b.left()), high = qMin(a.bottom(), b.bottom()) - qMax(a.top(), b.top());
    return (std::abs(wide) <= Hair && high > Hair) || (std::abs(high) <= Hair && wide > Hair);
}

bool free(const QRectF &one, const QList<QRectF> &others)
{
    return std::ranges::none_of(others, [&](const QRectF &other) { return over(one, other); });
}

// Along an edge of the length b at the position a: where it was dropped, or in line when that is close
qreal slide(qreal wanted, qreal size, qreal a, qreal b)
{
    const qreal snap = qMin(size, b) * 0.12, least = qMin(size, b) * 0.2;
    for (const qreal line : {a, a + b - size, a + (b - size) / 2})
        if (std::abs(wanted - line) < snap)
            return std::round(line);
    return std::round(qBound(a - size + least, wanted, a + b - least));
}

QList<QPointF> places(const QRectF &one, const QList<QRectF> &others)
{
    QList<QPointF> out;
    for (const QRectF &o : others) {
        const qreal x = slide(one.x(), one.width(), o.x(), o.width()), y = slide(one.y(), one.height(), o.y(), o.height());
        for (const QPointF &at : {QPointF(std::round(o.right()), y), QPointF(std::round(o.left() - one.width()), y), QPointF(x, std::round(o.bottom())), QPointF(x, std::round(o.top() - one.height()))})
            if (free(QRectF(at, one.size()), others))
                out << at;
    }
    return out;
}

QRectF closest(const QRectF &one, const QList<QRectF> &others)
{
    if (others.isEmpty())
        return one;
    const auto all = places(one, others); // never empty: beyond the outermost one there is always room
    const auto far = [&](const QPointF &at) { return QLineF(at, one.topLeft()).length(); };
    return all.isEmpty() ? one : QRectF(*std::ranges::min_element(all, {}, far), one.size());
}

QList<QRectF> fromCorner(QList<QRectF> all)
{
    QRectF whole;
    for (const QRectF &one : std::as_const(all))
        whole |= one;
    for (QRectF &one : all)
        one.moveTopLeft(QPointF(std::round(one.x() - whole.x()), std::round(one.y() - whole.y())));
    return all;
}

// One after the other, the closest first; `last` comes when all others have their place
QList<QRectF> join(QList<QRectF> all, int anchor, int last)
{
    if (all.isEmpty())
        return all;
    QList<QRectF> placed{all[anchor]};
    QList<int> left;
    for (int i = 0; i < all.size(); ++i)
        if (i != anchor)
            left << i;
    while (!left.isEmpty()) {
        int best = -1;
        qreal least = 0;
        for (const int i : std::as_const(left)) {
            if (i == last && left.size() > 1)
                continue;
            qreal far = 1e9;
            for (const QRectF &other : std::as_const(placed))
                far = qMin(far, touches(all[i], other) ? 0 : QLineF(all[i].center(), other.center()).length());
            if (best < 0 || far < least) {
                best = i;
                least = far;
            }
        }
        left.removeOne(best);
        const bool fine = free(all[best], placed) && std::ranges::any_of(placed, [&](const QRectF &other) { return touches(all[best], other); });
        if (!fine)
            all[best] = closest(all[best], placed);
        placed << all[best];
    }
    return fromCorner(all);
}
}

QList<QRectF> Layout::tidied(QList<QRectF> all, int anchor)
{
    return join(all, anchor, -1);
}

QList<QRectF> Layout::moved(QList<QRectF> all, int which, QPointF to)
{
    all[which].moveTopLeft(to);
    if (all.size() < 2)
        return fromCorner(all);
    return join(all, which == 0 ? 1 : 0, which);
}

QList<QRectF> Layout::resized(QList<QRectF> all, int which, QSizeF size)
{
    const QRectF before = all[which];
    for (int i = 0; i < all.size(); ++i) {
        if (i == which)
            continue;
        if (all[i].left() >= before.right() - Hair)
            all[i].translate(size.width() - before.width(), 0);
        if (all[i].top() >= before.bottom() - Hair)
            all[i].translate(0, size.height() - before.height());
    }
    all[which].setSize(size);
    return join(all, which, -1);
}

QList<QRectF> Layout::stepped(QList<QRectF> all, int which, int dx, int dy)
{
    const QRectF one = all[which];
    QList<QRectF> others = all;
    others.removeAt(which);
    QPointF best;
    qreal least = -1;
    for (const QRectF &o : std::as_const(others)) {
        const qreal xs[] = {o.left(), o.right() - one.width(), o.center().x() - one.width() / 2}, ys[] = {o.top(), o.bottom() - one.height(), o.center().y() - one.height() / 2};
        QList<QPointF> sides;
        for (const qreal y : ys)
            sides << QPointF(o.right(), y) << QPointF(o.left() - one.width(), y);
        for (const qreal x : xs)
            sides << QPointF(x, o.bottom()) << QPointF(x, o.top() - one.height());
        for (const QPointF &side : std::as_const(sides)) {
            const QPointF at(std::round(side.x()), std::round(side.y()));
            const QPointF way = at - one.topLeft();
            const qreal along = way.x() * dx + way.y() * dy, aside = std::abs(way.x() * dy) + std::abs(way.y() * dx);
            if (along <= Hair || !free(QRectF(at, one.size()), others))
                continue;
            const qreal far = along + 2 * aside; // rather straight
            if (least < 0 || far < least) {
                least = far;
                best = at;
            }
        }
    }
    return least < 0 ? all : moved(all, which, best);
}
