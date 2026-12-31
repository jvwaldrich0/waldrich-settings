// SPDX-License-Identifier: GPL-3.0-or-later
// Wherever a screen is dropped, all of them touch, none lies over another, and it starts at 0,0.
#include "layout.h"

#include <QRandomGenerator>
#include <QTest>

using namespace Qt::StringLiterals;

class TestLayout : public QObject
{
    Q_OBJECT
    static QString wrong(const QList<QRectF> &all)
    {
        const auto common = [](qreal a, qreal b, qreal c, qreal d) { return qMin(b, d) - qMax(a, c); };
        QRectF whole;
        QSet<int> reached{0};
        QList<int> next{0};
        while (!next.isEmpty()) {
            const QRectF a = all[next.takeFirst()];
            for (int i = 0; i < all.size(); ++i) {
                const qreal wide = common(a.left(), a.right(), all[i].left(), all[i].right()), high = common(a.top(), a.bottom(), all[i].top(), all[i].bottom());
                if (!reached.contains(i) && ((qAbs(wide) <= 1 && high > 1) || (qAbs(high) <= 1 && wide > 1))) {
                    reached << i;
                    next << i;
                }
            }
        }
        for (int i = 0; i < all.size(); ++i) {
            whole |= all[i];
            for (int k = 0; k < i; ++k)
                if (common(all[i].left(), all[i].right(), all[k].left(), all[k].right()) > 1 && common(all[i].top(), all[i].bottom(), all[k].top(), all[k].bottom()) > 1)
                    return u"%1 lies over %2"_s.arg(i).arg(k);
        }
        return reached.size() != all.size() ? u"not all touch"_s : whole.topLeft() != QPointF() ? u"not at 0,0"_s : QString();
    }

private Q_SLOTS:
    void sides()
    {
        const QList<QRectF> two{{0, 0, 1920, 1080}, {1920, 0, 1280, 720}};
        QCOMPARE(Layout::moved(two, 1, {-1300, 20}), QList<QRectF>({{1280, 0, 1920, 1080}, {0, 0, 1280, 720}})); // left of it, in line
        QCOMPARE(Layout::moved(two, 1, {300, 1000})[1], QRectF(320, 1080, 1280, 720)); // below, in the middle
        QCOMPARE(Layout::moved(two, 1, {9000, 300})[1], QRectF(1920, 360, 1280, 720)); // far away: it comes back, at the bottom edge
    }
    void sizes() // the one at the right goes along
    {
        const QList<QRectF> three{{0, 0, 1920, 1080}, {1920, 0, 1920, 1080}, {3840, 0, 1920, 1080}};
        QCOMPARE(Layout::resized(three, 0, {1280, 720}), QList<QRectF>({{0, 0, 1280, 720}, {1280, 0, 1920, 1080}, {3200, 0, 1920, 1080}}));
        QCOMPARE(Layout::resized(three, 1, {1080, 1920})[2], QRectF(3000, 0, 1920, 1080));
    }
    void keys()
    {
        QList<QRectF> all{{0, 0, 1920, 1080}, {1920, 0, 1920, 1080}};
        all = Layout::stepped(all, 1, 0, 1);
        QCOMPARE(all[1].topLeft(), QPointF(0, 1080));
        all = Layout::stepped(all, 1, -1, 0);
        QCOMPARE(all[1].topLeft(), QPointF(0, 0));
        QCOMPARE(all[0].x(), 1920.0);
        QCOMPARE(Layout::stepped(all, 1, -1, 0), all); // there is nothing further left
    }
    void gone() // the one in the middle was switched off
    {
        QCOMPARE(Layout::tidied({{0, 0, 1920, 1080}, {3840, 0, 1920, 1080}})[1], QRectF(1920, 0, 1920, 1080));
        QCOMPARE(Layout::tidied({}), QList<QRectF>());
        QCOMPARE(Layout::moved({{5, 5, 800, 600}}, 0, {70, 80}), QList<QRectF>({{0, 0, 800, 600}}));
    }
    void anywhere()
    {
        QRandomGenerator random(7);
        for (int round = 0; round < 4000; ++round) {
            QList<QRectF> all;
            const int count = random.bounded(2, 6);
            for (int i = 0; i < count; ++i)
                all << QRectF(random.bounded(6000) - 3000, random.bounded(4000) - 2000, (640 + random.bounded(3200)) / (1 + random.bounded(8) * 0.25), (480 + random.bounded(1700)) / (1 + random.bounded(8) * 0.25));
            all = Layout::tidied(all);
            QCOMPARE(wrong(all), QString());
            const int which = random.bounded(count);
            QCOMPARE(wrong(Layout::moved(all, which, {random.bounded(9000) - 4500.0, random.bounded(6000) - 3000.0})), QString());
            QCOMPARE(wrong(Layout::resized(all, which, {300.0 + random.bounded(4000), 300.0 + random.bounded(3000)})), QString());
            QCOMPARE(wrong(Layout::stepped(all, which, random.bounded(2) ? 1 : -1, 0)), QString());
        }
    }
};

QTEST_GUILESS_MAIN(TestLayout)

#include "tst_layout.moc"
