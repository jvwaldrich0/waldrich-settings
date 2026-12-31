// SPDX-License-Identifier: GPL-3.0-or-later
#include "module.h"

#include <KCModuleLoader>
#include <KPluginFactory>
#include <QApplication>
#include <QTimer>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

Module::Module(const KPluginMetaData &data, const std::shared_ptr<QQmlEngine> &engine, QWidget *place)
{
    // KCModuleLoader shows an error as if it were a module, so whether it can be loaded is asked before
    const auto factory = KPluginFactory::loadFactory(data);
    if (!factory) {
        m_error = factory.errorString;
        return;
    }
    m_module = KCModuleLoader::loadModule(data, place, {}, engine);
    if (!m_module || !m_module->metaData().isValid() || !m_module->widget()) {
        delete m_module;
        m_error = tr("The module couldn't be started.");
        return;
    }
    m_widget = m_module->widget();
    for (auto signal : {&KAbstractConfigModule::needsSaveChanged, &KAbstractConfigModule::representsDefaultsChanged, &KAbstractConfigModule::buttonsChanged, &KAbstractConfigModule::authActionNameChanged})
        connect(m_module, signal, this, &Module::stateChanged);
    connect(m_module, &KAbstractConfigModule::needsSaveChanged, this, [this] { settle(false); });
    m_settling = true;
    qApp->installEventFilter(this);
    QTimer::singleShot(3s, this, [this] { settle(true); });
    m_module->load();
    settle(false);
}

// Some modules say that there is something to apply just because they were opened. Until somebody touches it, or
// a moment has passed, that isn't so, and nobody is asked about changes they didn't make.
void Module::settle(bool over)
{
    if (!m_settling)
        return;
    if (m_module && m_module->needsSave())
        m_module->setNeedsSave(false);
    if (over) {
        m_settling = false;
        qApp->removeEventFilter(this);
    }
}

bool Module::eventFilter(QObject *object, QEvent *event)
{
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::KeyPress:
    case QEvent::Wheel:
    case QEvent::TouchBegin:
    case QEvent::TabletPress:
    case QEvent::DragEnter:
        if (auto *widget = qobject_cast<QWidget *>(object); widget && m_widget && (widget == m_widget || m_widget->isAncestorOf(widget)))
            settle(true);
        break;
    default:
        break;
    }
    return false;
}

Module::~Module()
{
    disconnect(m_module, nullptr, this, nullptr);
    const QPointer<QWidget> widget = m_widget;
    delete m_module;
    delete widget;
}

// A module that asks for a password waits for the answer in save(), and the window goes on meanwhile: nothing may take the module away then.
void Module::apply()
{
    if (m_busy || !m_module)
        return;
    m_busy = true;
    Q_EMIT stateChanged();
    m_module->save();
    m_busy = false;
    Q_EMIT stateChanged();
}

void Module::reset()
{
    if (!m_busy && m_module)
        m_module->load();
}

void Module::defaults()
{
    if (m_busy || !m_module)
        return;
    settle(true); // from here on it is what the user wants
    m_module->defaults();
}
