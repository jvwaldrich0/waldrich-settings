// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <KCModule>
#include <KPluginMetaData>
#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <memory>

// One module of Plasma, loaded in this program the way System Settings does it, and what its buttons can do now.
class Module : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool changed READ changed NOTIFY stateChanged) // there is something to apply
    Q_PROPERTY(bool standard READ standard NOTIFY stateChanged) // everything is as Plasma brings it
    Q_PROPERTY(bool canApply READ canApply NOTIFY stateChanged) // the others apply by themselves, or have nothing to change
    Q_PROPERTY(bool canDefault READ canDefault NOTIFY stateChanged)
    Q_PROPERTY(bool admin READ admin NOTIFY stateChanged) // applying asks for the password of an administrator
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged) // it applies, and may wait for a password
    Q_PROPERTY(QString error MEMBER m_error CONSTANT) // why it isn't here

public:
    Module(const KPluginMetaData &data, const std::shared_ptr<QQmlEngine> &engine, QWidget *place);
    ~Module() override;

    QWidget *widget() const { return m_widget; }
    bool changed() const { return m_module && m_module->needsSave(); }
    bool standard() const { return !m_module || m_module->representsDefaults(); }
    bool canApply() const { return m_module && m_module->buttons().testFlag(KAbstractConfigModule::Apply); }
    bool canDefault() const { return m_module && m_module->buttons().testFlag(KAbstractConfigModule::Default); }
    bool admin() const { return m_module && m_module->needsAuthorization(); }
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }

    Q_INVOKABLE void apply();
    Q_INVOKABLE void reset();
    Q_INVOKABLE void defaults();

    bool eventFilter(QObject *object, QEvent *event) override;

Q_SIGNALS:
    void stateChanged();

private:
    void settle(bool over);

    QPointer<KCModule> m_module;
    QPointer<QWidget> m_widget;
    QString m_error;
    bool m_busy = false, m_settling = false;
};
