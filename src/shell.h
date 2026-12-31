// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "catalog.h"
#include "frame.h"
#include "module.h"

#include <QImage>
#include <QQuickWidget>
#include <QScrollArea>
#include <QSet>
#include <QUrl>

using namespace Qt::StringLiterals;

class Bluetooth;
class Keyboard;
class Network;
class Pointers;
class Power;
class Quick;
class Screens;

// The window. What is of this app is QML that fills it; a module of Plasma is a widget, and lies over the place that
// the QML keeps for it. The modules of today are QML inside of a widget, and the older ones widgets, so this takes both.
class Shell : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(bool filled READ filled NOTIFY windowChanged) // no round corners
    Q_PROPERTY(bool live READ live NOTIFY windowChanged) // the window has the keyboard
    Q_PROPERTY(bool blur READ blur NOTIFY windowChanged)
    Q_PROPERTY(QString page READ page NOTIFY pageChanged) // the id of a page, or of a group: a list of its pages
    Q_PROPERTY(QVariantMap info READ info NOTIFY pageChanged)
    Q_PROPERTY(QVariantList groups READ groups NOTIFY pagesChanged)
    Q_PROPERTY(Module *module READ module NOTIFY moduleChanged) // null while it loads
    Q_PROPERTY(bool covered MEMBER m_covered WRITE cover NOTIFY coveredChanged) // the list lies over the module, in a narrow window
    Q_PROPERTY(QUrl asking READ asking NOTIFY askingChanged) // a picture of the module while the question about its changes is open; "" when there is none
    Q_PROPERTY(QString askingName READ askingName NOTIFY askingChanged)

public:
    explicit Shell(const QString &page, QWidget *parent = nullptr);
    ~Shell() override;

    bool filled() const { return windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen); }
    bool live() const { return isActiveWindow(); }
    bool blur() const { return m_frame.blur(); }
    QString page() const { return m_page; }
    QVariantMap info() const;
    QVariantList groups() const;
    Module *module() const { return m_module.get(); }
    QUrl asking() const { return m_asking ? QUrl(u"image://shot/"_s + QString::number(m_shots)) : QUrl(); }
    QString askingName() const;
    void cover(bool covered);
    QQuickWidget *face() const { return m_face; }
    Screens *screens() const { return m_screens; }
    Power *power() const { return m_power; }
    Network *network() const { return m_network; }
    Bluetooth *bluetooth() const { return m_bluetooth; }
    Keyboard *keyboard() const { return m_keyboard; }
    Pointers *pointers() const { return m_pointers; }

    Q_INVOKABLE void open(const QString &page); // asks first when there are changes
    Q_INVOKABLE void answer(const QString &what); // "apply", "discard" or "stay"
    Q_INVOKABLE void back(); // to the group of the module
    Q_INVOKABLE QVariantList list(const QString &group) const; // [{ title, pages }]
    Q_INVOKABLE QVariantList find(const QString &words) const;
    Q_INVOKABLE QVariantMap about(const QString &page) const; // empty when it isn't there; "titled" when the module shows its name by itself, "useful" when it has something to do here
    Q_INVOKABLE void place(qreal x, qreal y, qreal width, qreal height); // of the module
    Q_INVOKABLE void enter(); // the keyboard goes into the module
    Q_INVOKABLE void ownWindow(const QString &page);
    Q_INVOKABLE bool canOwnWindow() const;
    Q_INVOKABLE void shut() { close(); }
    Q_INVOKABLE void minimize() { showMinimized(); }
    Q_INVOKABLE void fill() { filled() ? showNormal() : showMaximized(); }
    Q_INVOKABLE void drag();
    Q_INVOKABLE void stretch(int edges);
    void come(const QString &page, const QString &token); // from outside

Q_SIGNALS:
    void windowChanged();
    void pageChanged();
    void pagesChanged();
    void moduleChanged();
    void askingChanged();
    void coveredChanged();
    void searchAsked(); // Ctrl+F
    void moreAsked(const QString &page); // what somebody wants is in this module of Plasma
    void sideAsked(); // the keyboard goes back to the list
    void failed(const QString &text);

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    QVariantMap describe(const Page &page) const;
    bool shown(const Page &page) const { return !m_useless.contains(page.id); }
    void go(const QString &page);
    void load();
    void unload();
    void showModule(); // or not
    void arrive(); // at a page of this app that needs something
    void leave();
    bool pending() const; // there is something that isn't in use yet
    bool held() const; // nothing may leave the page now
    void askUse();

    static constexpr auto Closing = "\n"; // where to go after the question, when it is out of the window
    const Catalog m_catalog;
    QSet<QString> m_useless; // modules that say they have nothing to do on this computer
    QString m_page, m_next;
    QQuickWidget *m_face;
    QWidget *m_place; // of the module
    QScrollArea *m_scroll; // in there, for the modules of widgets: those of QML fit themselves in
    Frame m_frame;
    std::shared_ptr<QQmlEngine> m_engine; // of the modules
    std::unique_ptr<Module> m_module;
    QImage m_shot;
    int m_shots = 0;
    bool m_asking = false, m_covered = false, m_wantsKeys = false;
    Quick *m_quick;
    Screens *m_screens;
    Power *m_power;
    Network *m_network;
    Bluetooth *m_bluetooth;
    Keyboard *m_keyboard;
    Pointers *m_pointers;
};
