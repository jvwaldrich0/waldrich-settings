// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QSizeF>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class QWidget;

// The screens as the page shows them, with changes that aren't in use yet. What is in use is read and changed by
// another program (keeper.h), which also takes a change back when nobody confirms it.
class Screens : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_PROPERTY(bool known READ known NOTIFY listChanged) // it was asked, and there may be none
    Q_PROPERTY(QVariantList list READ list NOTIFY listChanged)
    Q_PROPERTY(bool changed READ changed NOTIFY listChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(int asking READ asking NOTIFY askingChanged) // seconds until the change goes back, 0 when there is no question
    Q_PROPERTY(bool night READ night NOTIFY nightChanged)
    Q_PROPERTY(bool canNight READ canNight NOTIFY nightChanged)

public:
    explicit Screens(QWidget *window);
    ~Screens() override;

    bool known() const { return m_known; }
    QVariantList list() const;
    bool changed() const { return m_wanted != m_now; }
    bool busy() const { return m_busy; }
    int asking() const { return m_left; }
    bool night() const { return m_night; }
    bool canNight() const { return m_canNight; }

    void watch(bool on); // only while the page is open
    Q_INVOKABLE void set(const QString &name, const QString &what, const QVariant &value);
    Q_INVOKABLE void move(const QString &name, qreal x, qreal y);
    Q_INVOKABLE void step(const QString &name, int dx, int dy);
    Q_INVOKABLE void pickProfile(const QString &name);
    Q_INVOKABLE void setNight(bool on);
    Q_INVOKABLE void apply();
    Q_INVOKABLE void reset();
    Q_INVOKABLE void keep();
    Q_INVOKABLE void back();

    static QSizeF sizeOf(const QJsonObject &screen); // as the desktop counts it: turned and scaled
    static bool isProfile(const QString &path); // an ICC file
    static QString program; // for the tests, as the next one
    static int patience; // ms until it goes back

Q_SIGNALS:
    void listChanged();
    void busyChanged();
    void askingChanged();
    void nightChanged();
    void settled(bool kept);
    void failed(const QString &text);

private:
    void read();
    void heard(const QJsonObject &line);
    void tell(const QJsonObject &line);
    void setBusy(bool busy);
    int find(const QString &name) const;
    int main() const;
    QList<int> placed() const; // those that have a place of their own
    QList<QRectF> rects() const;
    void place(const QList<QRectF> &rects);
    void readNight();

    QWidget *const m_window;
    QPointer<QProcess> m_keeper;
    QJsonArray m_now, m_wanted;
    QTimer m_second, m_late;
    int m_left = 0;
    bool m_known = false, m_busy = false, m_night = false, m_canNight = false, m_watching = false;
};
