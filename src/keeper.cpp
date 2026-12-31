// SPDX-License-Identifier: GPL-3.0-or-later
#include "keeper.h"

#include <KScreen/ConfigMonitor>
#include <KScreen/GetConfigOperation>
#include <KScreen/Mode>
#include <KScreen/Output>
#include <KScreen/SetConfigOperation>
#include <QGuiApplication>
#include <QHash>
#include <QJsonDocument>
#include <QSocketNotifier>
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <csignal>
#include <unistd.h>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using KScreen::Output;

static KScreen::OutputPtr named(const KScreen::ConfigPtr &config, const QString &name)
{
    const auto all = config->connectedOutputs();
    const auto at = std::ranges::find_if(all, [&](const KScreen::OutputPtr &one) { return one->name() == name; });
    return at == all.end() ? KScreen::OutputPtr() : *at;
}

QJsonArray Keeper::describe(const KScreen::ConfigPtr &config)
{
    QJsonArray out;
    auto all = config->connectedOutputs().values();
    std::ranges::sort(all, {}, [](const KScreen::OutputPtr &one) { return one->name(); });
    for (const KScreen::OutputPtr &one : std::as_const(all)) {
        const auto caps = one->capabilities();
        QJsonArray modes;
        const auto known = one->modes();
        for (const KScreen::ModePtr &mode : known)
            modes << QJsonObject{{u"width"_s, mode->size().width()}, {u"height"_s, mode->size().height()}, {u"rate"_s, mode->refreshRate()}, {u"best"_s, one->preferredModes().contains(mode->id())}};
        const KScreen::ModePtr mode = one->currentMode() ? one->currentMode() : one->preferredMode();
        const KScreen::OutputPtr source = one->replicationSource() ? config->output(one->replicationSource()) : nullptr;
        const QString about = QStringList{one->vendor(), one->model()}.join(u' ').simplified();
        out << QJsonObject{{u"name"_s, one->name()}, {u"about"_s, about}, {u"builtIn"_s, one->type() == Output::Panel}, {u"on"_s, one->isEnabled()}, {u"order"_s, int(one->priority())},
            {u"x"_s, one->pos().x()}, {u"y"_s, one->pos().y()}, {u"width"_s, mode ? mode->size().width() : 0}, {u"height"_s, mode ? mode->size().height() : 0}, {u"rate"_s, mode ? mode->refreshRate() : 0},
            {u"modes"_s, modes}, {u"scale"_s, one->scale()}, {u"rotation"_s, int(one->rotation())}, {u"mirror"_s, source ? source->name() : QString()},
            {u"canVrr"_s, caps.testFlag(Output::Capability::Vrr)}, {u"vrr"_s, int(one->vrrPolicy())}, {u"canHdr"_s, caps.testFlag(Output::Capability::HighDynamicRange)}, {u"hdr"_s, one->isHdrEnabled()},
            {u"canProfile"_s, caps.testFlag(Output::Capability::IccProfile)}, {u"canOwnProfile"_s, caps.testFlag(Output::Capability::BuiltInColorProfile)}, {u"profile"_s, int(one->colorProfileSource())}, {u"profileFile"_s, one->iccProfilePath()}};
    }
    return out;
}

bool Keeper::risky(const QJsonArray &before, const QJsonArray &after)
{
    QHash<QString, QJsonObject> old;
    for (const auto &one : before)
        old.insert(one["name"_L1].toString(), one.toObject());
    return std::ranges::any_of(after, [&](const auto &one) {
        const QJsonObject was = old.value(one["name"_L1].toString());
        return std::ranges::any_of(std::initializer_list<QLatin1StringView>{"on"_L1, "width"_L1, "height"_L1, "rate"_L1, "scale"_L1, "rotation"_L1, "mirror"_L1, "vrr"_L1, "hdr"_L1}, [&](QLatin1StringView key) {
            const QJsonValue a = was[key], b = one[key];
            return a.isDouble() && b.isDouble() ? std::abs(a.toDouble() - b.toDouble()) > 0.001 : a != b;
        });
    });
}

Keeper::Keeper(std::chrono::milliseconds patience)
    : m_patience(patience)
{
    m_wait.setSingleShot(true);
    connect(&m_wait, &QTimer::timeout, this, [this] { back([] { say({{u"settled"_s, u"back"_s}}); }); });
    connect(new KScreen::GetConfigOperation, &KScreen::ConfigOperation::finished, this, [this](KScreen::ConfigOperation *got) {
        if (got->hasError() || !got->config()) {
            say({{u"failed"_s, got->errorString()}, {u"screens"_s, QJsonArray()}});
            return;
        }
        m_config = got->config();
        KScreen::ConfigMonitor::instance()->addConfig(m_config);
        connect(KScreen::ConfigMonitor::instance(), &KScreen::ConfigMonitor::configurationChanged, this, [this] { say({{u"screens"_s, describe(m_config)}}); });
        say({{u"screens"_s, describe(m_config)}});
    });
    auto *input = new QSocketNotifier(STDIN_FILENO, QSocketNotifier::Read, this);
    connect(input, &QSocketNotifier::activated, this, &Keeper::read);
}

void Keeper::say(const QJsonObject &line)
{
    const QByteArray text = QJsonDocument(line).toJson(QJsonDocument::Compact) + '\n';
    for (qsizetype at = 0; at < text.size();) {
        const ssize_t n = ::write(STDOUT_FILENO, text.constData() + at, text.size() - at);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return; // nobody listens any more
        at += n;
    }
}

void Keeper::read()
{
    char buffer[16384];
    const ssize_t n = ::read(STDIN_FILENO, buffer, sizeof buffer);
    if (n < 0 && (errno == EINTR || errno == EAGAIN))
        return;
    if (n <= 0) {
        static_cast<QSocketNotifier *>(sender())->setEnabled(false);
        end();
        return;
    }
    m_input.append(buffer, n);
    for (qsizetype at; (at = m_input.indexOf('\n')) >= 0; m_input.remove(0, at + 1))
        heard(QJsonDocument::fromJson(m_input.first(at)).object());
}

void Keeper::heard(const QJsonObject &line)
{
    const QString what = line["do"_L1].toString();
    if (what == "apply"_L1)
        apply(line["screens"_L1].toArray());
    else if (what == "keep"_L1 && m_wait.isActive()) {
        m_wait.stop();
        m_before = {};
        say({{u"settled"_s, u"kept"_s}});
    } else if (what == "back"_L1 && m_wait.isActive()) {
        m_wait.stop();
        back([] { say({{u"settled"_s, u"back"_s}}); });
    }
}

// The window is gone. What nobody said yes to goes back first.
void Keeper::end()
{
    m_over = true;
    if (m_busy) // set() comes back here
        return;
    if (m_before.isEmpty()) {
        QCoreApplication::quit();
        return;
    }
    m_wait.stop();
    QTimer::singleShot(8s, qApp, &QCoreApplication::quit);
    back([] { QCoreApplication::quit(); });
}

void Keeper::apply(const QJsonArray &wanted)
{
    if (!m_config || m_busy || !m_before.isEmpty())
        return;
    const QJsonArray before = describe(m_config);
    const bool ask = risky(before, wanted);
    if (ask)
        m_before = before; // from here on also when the window goes away in the middle of it
    set(wanted, [this, ask](const QString &error) {
        if (!error.isEmpty()) {
            m_before = {};
            say({{u"failed"_s, error}});
        } else if (ask) {
            m_wait.start(m_patience);
            say({{u"asking"_s, qint64(std::chrono::ceil<std::chrono::seconds>(m_patience).count())}});
        } else
            say({{u"settled"_s, u"kept"_s}});
    });
}

void Keeper::back(const std::function<void()> &then)
{
    const QJsonArray before = std::exchange(m_before, {});
    set(before, [this, before, then](const QString &error) {
        if (error.isEmpty()) {
            then();
            return;
        }
        QTimer::singleShot(1s, this, [this, before, then] { set(before, [then](const QString &) { then(); }); }); // once more: a screen that is just coming back can refuse
    });
}

void Keeper::set(const QJsonArray &wanted, const std::function<void(const QString &)> &then)
{
    const KScreen::ConfigPtr config = m_config->clone();
    QMap<int, KScreen::OutputPtr> order;
    for (const auto &value : wanted) {
        const QJsonObject one = value.toObject();
        const KScreen::OutputPtr out = named(config, one["name"_L1].toString());
        if (!out) // unplugged meanwhile
            continue;
        const QSize size(one["width"_L1].toInt(), one["height"_L1].toInt());
        KScreen::ModePtr best;
        const auto modes = out->modes();
        for (const KScreen::ModePtr &mode : modes)
            if (mode->size() == size && (!best || std::abs(mode->refreshRate() - one["rate"_L1].toDouble()) < std::abs(best->refreshRate() - one["rate"_L1].toDouble())))
                best = mode;
        if (best)
            out->setCurrentModeId(best->id());
        out->setEnabled(one["on"_L1].toBool());
        out->setPos({one["x"_L1].toInt(), one["y"_L1].toInt()});
        out->setScale(one["scale"_L1].toDouble(1));
        out->setRotation(Output::Rotation(one["rotation"_L1].toInt(1)));
        const KScreen::OutputPtr source = named(config, one["mirror"_L1].toString());
        out->setReplicationSource(source && source != out ? source->id() : 0);
        const auto caps = out->capabilities();
        if (caps.testFlag(Output::Capability::Vrr))
            out->setVrrPolicy(Output::VrrPolicy(one["vrr"_L1].toInt()));
        if (caps.testFlag(Output::Capability::HighDynamicRange)) {
            const bool hdr = one["hdr"_L1].toBool();
            if (hdr != out->isHdrEnabled() && caps.testFlag(Output::Capability::WideColorGamut))
                out->setWcgEnabled(hdr); // together, as System Settings does it
            out->setHdrEnabled(hdr);
        }
        if (caps.testFlag(Output::Capability::IccProfile)) {
            out->setIccProfilePath(one["profileFile"_L1].toString());
            out->setColorProfileSource(Output::ColorProfileSource(one["profile"_L1].toInt()));
        }
        if (out->isEnabled())
            order.insert(one["order"_L1].toInt() * 1000 + int(order.size()), out);
    }
    QMap<KScreen::OutputPtr, uint32_t> priorities;
    uint32_t next = 1;
    for (const KScreen::OutputPtr &out : std::as_const(order))
        priorities.insert(out, next++);
    config->setOutputPriorities(priorities);

    if (!KScreen::Config::canBeApplied(config, KScreen::Config::ValidityFlag::RequireAtLeastOneEnabledScreen)) {
        then(u"refused"_s);
        return;
    }
    m_busy = true;
    connect(new KScreen::SetConfigOperation(config), &KScreen::ConfigOperation::finished, this, [this, then](KScreen::ConfigOperation *done) {
        m_busy = false;
        const QString error = done->hasError() ? (done->errorString().isEmpty() ? u"refused"_s : done->errorString()) : QString();
        then(error);
        if (m_over)
            end();
    });
}

int Keeper::run(int argc, char **argv)
{
    ::setsid(); // Ctrl+C in the terminal of the window isn't for this one
    std::signal(SIGPIPE, SIG_IGN);
    // the window may be on X11 inside of a Wayland session, where only a program on Wayland can do this
    if (!qEnvironmentVariableIsSet("KSCREEN_BACKEND") && qEnvironmentVariableIsSet("WAYLAND_DISPLAY"))
        qputenv("QT_QPA_PLATFORM", "wayland");
    QGuiApplication app(argc, argv);
    app.setDesktopFileName(QStringLiteral(APP_ID));
    app.setQuitOnLastWindowClosed(false);
    const int wanted = argc > 2 ? QByteArray(argv[2]).toInt() : 0;
    Keeper keeper(wanted > 0 ? std::chrono::milliseconds(wanted) : 15s);
    return QGuiApplication::exec();
}
