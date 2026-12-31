// SPDX-License-Identifier: GPL-3.0-or-later
#include "shell.h"
#include "bluetooth.h"
#include "icons.h"
#include "keyboard.h"
#include "launch.h"
#include "network.h"
#include "pointers.h"
#include "power.h"
#include "quick.h"
#include "screens.h"

#include <KCModuleData>
#include <KPluginFactory>
#include <KWindowSystem>
#include <QApplication>
#include <QCloseEvent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QScreen>
#include <QShortcut>
#include <QStandardPaths>
#include <QTimer>

namespace
{
class Shots : public QQuickImageProvider
{
public:
    explicit Shots(const std::function<QImage()> &now)
        : QQuickImageProvider(QQuickImageProvider::Image)
        , m_now(now)
    {
    }
    QImage requestImage(const QString &, QSize *size, const QSize &) override
    {
        const QImage now = m_now();
        if (size)
            *size = now.size();
        return now;
    }

private:
    const std::function<QImage()> m_now;
};
}

Shell::Shell(const QString &page, QWidget *parent)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint)
    , m_catalog(qGuiApp->platformName() == "xcb"_L1 ? u"xcb"_s : u"wayland"_s)
    , m_page(Catalog::Quick)
    , m_face(new QQuickWidget(this))
    , m_place(new QWidget(this))
    , m_scroll(new QScrollArea(m_place))
    , m_quick(new Quick(this))
    , m_screens(new Screens(this))
    , m_power(new Power(this))
    , m_network(new Network(this))
    , m_bluetooth(new Bluetooth(this))
    , m_keyboard(new Keyboard(this))
    , m_pointers(new Pointers(this))
{
    setAttribute(Qt::WA_TranslucentBackground);
    const QSize room = screen()->availableSize();
    resize(qMin(1080, room.width() * 9 / 10), qMin(720, room.height() * 9 / 10));
    setMinimumSize(qMin(420, room.width()), qMin(360, room.height()));
    connect(&m_frame, &Frame::blurChanged, this, &Shell::windowChanged);

    m_place->hide();
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);

    m_face->setAttribute(Qt::WA_TranslucentBackground);
    m_face->setClearColor(Qt::transparent);
    m_face->setResizeMode(QQuickWidget::SizeRootObjectToView);
    m_face->engine()->addImageProvider(u"theme"_s, new Icons);
    m_face->engine()->addImageProvider(u"small"_s, new Thumbnails);
    m_face->engine()->addImageProvider(u"code"_s, new Shots([this] { return m_network->code(); }));
    m_face->engine()->addImageProvider(u"shot"_s, new Shots([this] { return m_shot; }));
    m_face->setInitialProperties({{u"shell"_s, QVariant::fromValue(this)}, {u"quick"_s, QVariant::fromValue(m_quick)}, {u"screens"_s, QVariant::fromValue(m_screens)}, {u"power"_s, QVariant::fromValue(m_power)},
        {u"network"_s, QVariant::fromValue(m_network)}, {u"bluetooth"_s, QVariant::fromValue(m_bluetooth)}, {u"keyboard"_s, QVariant::fromValue(m_keyboard)}, {u"pointers"_s, QVariant::fromValue(m_pointers)}});
    connect(m_quick, &Quick::failed, this, &Shell::failed);
    connect(m_screens, &Screens::failed, this, &Shell::failed);
    connect(m_power, &Power::failed, this, &Shell::failed);
    connect(m_network, &Network::failed, this, &Shell::failed);
    connect(m_network, &Network::needsMore, this, [this] { Q_EMIT moreAsked(u"kcm_networkmanagement"_s); });
    connect(m_bluetooth, &Bluetooth::failed, this, &Shell::failed);
    connect(m_pointers, &Pointers::failed, this, &Shell::failed);
    // the page of the tablet is there while one is connected
    m_useless << Catalog::Tablet;
    connect(m_pointers, &Pointers::changed, this, [this] {
        const bool none = m_pointers->tablets().isEmpty();
        if (none == m_useless.contains(Catalog::Tablet))
            return;
        none ? void(m_useless.insert(Catalog::Tablet)) : void(m_useless.remove(Catalog::Tablet));
        Q_EMIT pagesChanged();
    });
    m_pointers->refresh();
    // the page is left once the new screens are confirmed; when they go back, it stays
    connect(m_screens, &Screens::settled, this, [this](bool kept) {
        if (const QString next = std::exchange(m_next, {}); kept && !next.isEmpty())
            go(next);
    });

    // as widgets, so that they work with the keyboard in a module too. One that a module has as well comes by turns
    const auto keys = [this](const QList<QKeySequence> &all, auto act) {
        auto *one = new QShortcut(this);
        one->setKeys(all);
        connect(one, &QShortcut::activated, this, act);
        connect(one, &QShortcut::activatedAmbiguously, this, act);
    };
    keys({QKeySequence::Quit, QKeySequence::Close}, [this] { close(); });
    keys({QKeySequence::Find, QKeySequence(Qt::CTRL | Qt::Key_K)}, [this] {
        if (m_asking)
            return;
        m_face->setFocus();
        Q_EMIT searchAsked();
    });
    keys({QKeySequence(Qt::ALT | Qt::Key_Left)}, &Shell::back);
    keys({QKeySequence(Qt::Key_F6)}, [this] {
        if (m_asking)
            return;
        if (m_place->isAncestorOf(focusWidget()) || !m_place->isVisible()) {
            m_face->setFocus();
            Q_EMIT sideAsked();
        } else
            enter();
    });

    if (const QString first = m_catalog.resolve(page); !first.isEmpty())
        m_page = first;
    m_face->loadFromModule("WaldrichSettings", "Main");
    m_face->setFocus();
    m_wantsKeys = m_page != Catalog::Quick;
    load();
    QTimer::singleShot(0, this, &Shell::askUse);
}

Shell::~Shell()
{
    unload();
    delete m_face; // before what it shows
}

QVariantMap Shell::describe(const Page &page) const
{
    const QString root = m_catalog.root(page.group);
    return {{u"id"_s, page.id}, {u"name"_s, page.name}, {u"about"_s, page.about}, {u"icon"_s, page.icon}, {u"path"_s, m_catalog.path(page)}, {u"root"_s, root}, {u"module"_s, page.module.isValid()},
        {u"titled"_s, page.module.isValid() && !page.module.fileName().contains("_qwidgets/"_L1)}, {u"useful"_s, shown(page)}};
}

QVariantMap Shell::info() const
{
    return about(m_page);
}

QVariantMap Shell::about(const QString &id) const
{
    if (const Page *one = m_catalog.page(id))
        return describe(*one);
    if (const Group *group = m_catalog.group(id))
        return {{u"id"_s, id}, {u"name"_s, group->name}, {u"icon"_s, group->icon}, {u"root"_s, id}, {u"module"_s, false}};
    return {};
}

QVariantList Shell::groups() const
{
    QVariantList out;
    const auto roots = m_catalog.roots();
    for (const Group *one : roots)
        if (!list(one->id).isEmpty())
            out << QVariantMap{{u"id"_s, one->id}, {u"name"_s, one->name}, {u"icon"_s, one->icon}};
    return out;
}

QVariantList Shell::list(const QString &root) const
{
    QVariantList out;
    const auto parts = m_catalog.parts(root);
    for (const Group *part : parts) {
        QVariantList pages;
        const auto all = m_catalog.in(part->id);
        for (const Page *page : all)
            if (shown(*page))
                pages << describe(*page);
        if (!pages.isEmpty())
            out << QVariantMap{{u"title"_s, part->id == root ? QString() : part->name}, {u"pages"_s, pages}};
    }
    return out;
}

QVariantList Shell::find(const QString &words) const
{
    QVariantList out;
    const auto hits = m_catalog.find(words);
    for (const Hit &hit : hits)
        if (shown(*hit.page))
            out << describe(*hit.page);
    return out;
}

QString Shell::askingName() const
{
    return info().value(u"name"_s).toString();
}

// Some modules say by themselves that there is nothing for them here: no touchpad, no Thunderbolt. Their page would be empty.
void Shell::askUse()
{
    for (const Page &page : m_catalog.pages()) {
        if (!page.asks)
            continue;
        const auto factory = KPluginFactory::loadFactory(page.module);
        KCModuleData *data = factory ? factory.plugin->create<KCModuleData>(this) : nullptr;
        if (!data)
            continue;
        const auto note = [this, data, id = page.id] {
            const bool useless = !data->isRelevant();
            if (useless == m_useless.contains(id))
                return;
            useless ? void(m_useless.insert(id)) : void(m_useless.remove(id));
            Q_EMIT pagesChanged();
        };
        connect(data, &KCModuleData::relevantChanged, this, note);
        note();
    }
}

void Shell::open(const QString &asked)
{
    const QString page = m_catalog.resolve(asked);
    if (page.isEmpty()) {
        Q_EMIT failed(tr("There is no page “%1” here.").arg(asked));
        return;
    }
    if (page == m_page || m_asking)
        return;
    go(page);
}

void Shell::back()
{
    if (const Page *one = m_catalog.page(m_page); one && one->module.isValid())
        open(m_catalog.root(one->group));
}

// Everything that leaves a page comes through here
void Shell::go(const QString &next)
{
    if (held())
        return;
    if (pending()) {
        m_shot = m_module ? m_place->grab().toImage() : QImage();
        ++m_shots;
        m_next = next;
        m_asking = true;
        showModule();
        m_face->setFocus();
        Q_EMIT askingChanged();
        return;
    }
    if (next == QLatin1StringView(Closing)) {
        close(); // nothing holds it now
        return;
    }
    const bool loaded = bool(m_module);
    unload();
    m_page = next;
    Q_EMIT pageChanged();
    if (loaded)
        Q_EMIT moduleChanged();
    load();
}

void Shell::answer(const QString &what)
{
    if (!m_asking || held())
        return;
    if (!m_module) { // the screens
        m_asking = false;
        const bool wanted = what == "apply"_L1;
        if (!wanted) {
            const QString next = std::exchange(m_next, {});
            if (what == "discard"_L1)
                m_screens->reset();
            Q_EMIT askingChanged();
            if (what == "discard"_L1)
                go(next);
            return;
        }
        m_screens->apply(); // goes on when it is settled
        Q_EMIT askingChanged();
        return;
    }
    if (what == "apply"_L1)
        m_module->apply();
    const bool stay = what == "stay"_L1 || (what == "apply"_L1 && m_module->changed()); // it couldn't be applied
    m_asking = false;
    m_shot = {};
    Q_EMIT askingChanged();
    if (stay) {
        showModule();
        m_wantsKeys = false;
        enter();
        if (what == "apply"_L1)
            Q_EMIT failed(tr("It couldn't be applied."));
        return;
    }
    const QString next = std::exchange(m_next, {});
    unload(); // with the changes that nobody wants
    Q_EMIT moduleChanged();
    go(next);
}

void Shell::load()
{
    const Page *one = m_catalog.page(m_page);
    if (!one || !one->module.isValid()) {
        arrive();
        return;
    }
    // The first look at a module takes a moment: its name is there before
    QTimer::singleShot(30, this, [this, id = m_page] {
        const Page *page = m_catalog.page(id);
        if (id != m_page || m_module)
            return;
        if (!m_engine)
            m_engine = std::make_shared<QQmlEngine>();
        m_module = std::make_unique<Module>(page->module, m_engine, m_place);
        if (QWidget *widget = m_module->widget()) {
            const bool titled = describe(*page).value(u"titled"_s).toBool();
            m_scroll->setVisible(!titled);
            titled ? widget->setGeometry(m_place->rect()) : m_scroll->setWidget(widget);
            widget->show();
            showModule();
        }
        Q_EMIT moduleChanged();
        if (std::exchange(m_wantsKeys, false))
            enter();
    });
}

void Shell::unload()
{
    leave();
    const auto old = std::move(m_module);
    showModule();
    m_scroll->takeWidget();
}

void Shell::arrive()
{
    if (m_page == Catalog::Displays)
        m_screens->watch(true);
    m_network->watch(m_page == Catalog::Wifi);
    m_bluetooth->watch(m_page == Catalog::Bluetooth);
    m_keyboard->watch(m_page == Catalog::Keyboard);
    if (m_page != Catalog::Power)
        return;
    // like a module: the page is there before
    QTimer::singleShot(30, this, [this] {
        if (m_page != Catalog::Power)
            return;
        if (!m_engine)
            m_engine = std::make_shared<QQmlEngine>();
        const Page *page = m_catalog.page(u"kcm_powerdevilprofilesconfig"_s);
        m_power->watch(page ? page->module : KPluginMetaData(), m_engine);
    });
}

void Shell::leave()
{
    m_screens->watch(false);
    m_power->rest();
    m_network->watch(false);
    m_bluetooth->watch(false);
    m_keyboard->watch(false);
}

bool Shell::pending() const
{
    return (m_module && m_module->changed()) || m_screens->changed();
}

bool Shell::held() const
{
    return (m_module && m_module->busy()) || m_screens->busy() || m_screens->asking() || m_power->busy();
}

// The module lies over the QML: what is to be seen over it needs it away.
void Shell::showModule()
{
    const bool on = m_module && m_module->widget() && !m_asking && !m_covered;
    if (!on && m_place->isAncestorOf(focusWidget()))
        m_face->setFocus(); // or Qt gives it to whatever comes next
    m_place->setVisible(on);
}

void Shell::cover(bool covered)
{
    if (covered == m_covered)
        return;
    m_covered = covered;
    showModule();
    Q_EMIT coveredChanged();
}

void Shell::place(qreal x, qreal y, qreal width, qreal height)
{
    m_place->setGeometry(QRectF(x, y, width, height).toAlignedRect());
    m_scroll->setGeometry(m_place->rect());
    if (QWidget *widget = m_module ? m_module->widget() : nullptr; widget && widget->parentWidget() == m_place)
        widget->setGeometry(m_place->rect());
}

void Shell::enter()
{
    QWidget *widget = m_module && !m_asking ? m_module->widget() : nullptr;
    if (!widget) {
        m_wantsKeys = true; // as soon as it is there, or the question is answered
        return;
    }
    if (widget->focusProxy() || widget->focusPolicy() & Qt::TabFocus)
        widget->setFocus(Qt::TabFocusReason);
    else // a module of widgets: the first one in it that takes the keyboard
        for (QWidget *next = widget->nextInFocusChain(); next && next != widget; next = next->nextInFocusChain())
            if (widget->isAncestorOf(next) && next->isVisible() && next->isEnabled() && next->focusPolicy() & Qt::TabFocus) {
                next->setFocus(Qt::TabFocusReason);
                break;
            }
}

bool Shell::canOwnWindow() const
{
    return !Launch::find(u"kcmshell6"_s).isEmpty() || !Launch::find(u"systemsettings"_s).isEmpty();
}

void Shell::ownWindow(const QString &page)
{
    const Page *one = m_catalog.page(page);
    if (!one || !one->module.isValid())
        return;
    for (const QString &name : {u"kcmshell6"_s, u"systemsettings"_s})
        if (const QString program = Launch::find(name); !program.isEmpty()) {
            Launch::start(windowHandle(), program, {one->id});
            return;
        }
}

void Shell::drag()
{
    windowHandle()->startSystemMove();
}

void Shell::stretch(int edges)
{
    windowHandle()->startSystemResize(Qt::Edges(edges));
}

void Shell::come(const QString &page, const QString &token)
{
    if (windowState() & Qt::WindowMinimized)
        showNormal();
    show();
    if (!token.isEmpty())
        KWindowSystem::setCurrentXdgActivationToken(token);
    KWindowSystem::activateWindow(windowHandle());
    if (page.isEmpty())
        return;
    open(page);
    if (const Page *one = m_catalog.page(m_page); one && one->module.isValid())
        enter();
}

void Shell::closeEvent(QCloseEvent *event)
{
    // Closing while the new screens wait for a yes is a no: they go back by themselves
    if (!m_screens->asking() && (pending() || held())) {
        event->ignore();
        if (!m_asking)
            go(QLatin1StringView(Closing));
        return;
    }
    event->accept();
    QTimer::singleShot(0, qApp, &QCoreApplication::quit); // whatever window a module left open
}

void Shell::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange || event->type() == QEvent::ActivationChange)
        Q_EMIT windowChanged();
}

void Shell::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_face->setGeometry(rect());
}

void Shell::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_frame.setWindow(windowHandle());
}
