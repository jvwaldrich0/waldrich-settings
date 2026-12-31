// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <KConfigWatcher>
#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

// The page Keyboard: what Plasma keeps in kxkbrc, kcminputrc and kwinrc, written the way its own module does, so that
// KWin takes it at once and System Settings shows the same.
class Keyboard : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_PROPERTY(QVariantList layouts READ layouts NOTIFY changed) // [{ id: "br:nodeadkeys", name }], the first one is used first; empty when the system decides
    Q_PROPERTY(QString systems READ systems NOTIFY changed) // the name of the layout that the system has, while there are none here
    Q_PROPERTY(bool full READ full NOTIFY changed) // there can be four
    Q_PROPERTY(QVariantList switches READ switches CONSTANT) // [{ value, name }]: keys to change the layout with
    Q_PROPERTY(QString switchKey READ switchKey NOTIFY changed)
    Q_PROPERTY(bool repeats READ repeats NOTIFY changed)
    Q_PROPERTY(int delay READ delay NOTIFY changed) // ms until a key repeats
    Q_PROPERTY(int rate READ rate NOTIFY changed) // times in a second
    Q_PROPERTY(int numLock READ numLock NOTIFY changed) // at the start of the session: 0 on, 1 off, 2 as it was
    Q_PROPERTY(QString method READ method NOTIFY changed) // the input method that is installed: "Fcitx 5", "IBus" or ""
    Q_PROPERTY(bool canUseMethod READ canUseMethod NOTIFY changed) // KWin can start it: only on Wayland
    Q_PROPERTY(bool usesMethod READ usesMethod NOTIFY changed)
    Q_PROPERTY(bool canConfigureMethod READ canConfigureMethod NOTIFY changed)

public:
    explicit Keyboard(QObject *parent);

    void watch(bool on); // while the page is open
    QVariantList layouts() const;
    QString systems() const { return m_systems; }
    bool full() const { return ids().size() >= 4; }
    QVariantList switches() const;
    QString switchKey() const;
    bool repeats() const;
    int delay() const;
    int rate() const;
    int numLock() const;
    QString method() const { return m_method; }
    bool canUseMethod() const { return !m_methodFile.isEmpty(); }
    bool usesMethod() const;
    bool canConfigureMethod() const { return !m_methodTool.isEmpty(); }

    Q_INVOKABLE QVariantList all() const; // [{ id, name }], by name
    Q_INVOKABLE void add(const QString &id);
    Q_INVOKABLE void remove(const QString &id);
    Q_INVOKABLE void move(const QString &id, int by);
    Q_INVOKABLE void setSwitchKey(const QString &option);
    Q_INVOKABLE void setRepeats(bool on);
    Q_INVOKABLE void setDelay(int ms);
    Q_INVOKABLE void setRate(int perSecond);
    Q_INVOKABLE void setNumLock(int state);
    Q_INVOKABLE void setUsesMethod(bool on);
    Q_INVOKABLE void configureMethod();

Q_SIGNALS:
    void changed();

private:
    QStringList ids() const;
    void setIds(const QStringList &ids);
    void tell() const; // KWin, and on X11 the daemon of Plasma
    void findMethod();
    void askSystem();
    static const QHash<QString, QString> &names(); // id: name

    KSharedConfig::Ptr m_layout, m_input, m_kwin;
    QList<KConfigWatcher::Ptr> m_watchers;
    QString m_systems, m_method, m_methodFile, m_methodTool;
};
