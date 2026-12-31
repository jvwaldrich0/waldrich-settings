// SPDX-License-Identifier: GPL-3.0-or-later
#include "screens.h"
#include "layout.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFile>
#include <QFileDialog>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QWidget>
#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

QString Screens::program;
int Screens::patience = 15000;

Screens::Screens(QWidget *window)
    : QObject(window)
    , m_window(window)
{
    m_late.setSingleShot(true);
    m_late.setInterval(12000); // the window can't be left while it is busy, so that has an end in any case
    connect(&m_late, &QTimer::timeout, this, [this] {
        setBusy(false);
        Q_EMIT failed(tr("The screens don't answer."));
        Q_EMIT settled(false);
    });
    m_second.setInterval(1000);
    connect(&m_second, &QTimer::timeout, this, [this] {
        m_left = qMax(1, m_left - 1); // the keeper says when it is over
        Q_EMIT askingChanged();
    });
}

Screens::~Screens()
{
    watch(false);
}

// --- the other program

void Screens::watch(bool on)
{
    if (on == m_watching)
        return;
    m_watching = on;
    if (!on) {
        // Its input ends, and it by itself after that. A QProcess that is deleted would kill it, in the middle of taking
        // something back: this one is left behind.
        if (m_keeper) {
            m_keeper->disconnect(this);
            m_keeper->waitForBytesWritten(1000);
            m_keeper->closeWriteChannel();
            QObject::connect(m_keeper, &QProcess::finished, m_keeper, &QObject::deleteLater);
            m_keeper = nullptr;
        }
        m_late.stop();
        m_known = m_busy = false;
        m_now = m_wanted = {};
        m_left = 0;
        m_second.stop();
        Q_EMIT listChanged();
        Q_EMIT busyChanged();
        Q_EMIT askingChanged();
        return;
    }
    readNight();
    m_keeper = new QProcess;
    m_keeper->setStandardErrorFile(QProcess::nullDevice());
    connect(m_keeper, &QProcess::readyReadStandardOutput, this, &Screens::read);
    const auto gone = [this] {
        m_known = true;
        m_now = m_wanted = {};
        m_left = 0;
        m_second.stop();
        setBusy(false);
        Q_EMIT listChanged();
        Q_EMIT askingChanged();
    };
    connect(m_keeper, &QProcess::finished, this, gone);
    connect(m_keeper, &QProcess::errorOccurred, this, gone);
    m_keeper->start(program.isEmpty() ? QCoreApplication::applicationFilePath() : program, {u"--screens"_s, QString::number(patience)});
}

void Screens::read()
{
    while (m_keeper && m_keeper->canReadLine())
        heard(QJsonDocument::fromJson(m_keeper->readLine()).object());
}

void Screens::heard(const QJsonObject &line)
{
    if (line.contains("screens"_L1)) {
        const QJsonArray now = line["screens"_L1].toArray();
        const auto names = [](const QJsonArray &all) {
            QStringList out;
            for (const auto &one : all)
                out << one["name"_L1].toString() + (one["on"_L1].toBool() ? u"+"_s : u"-"_s);
            return out;
        };
        // changes that somebody makes here survive news from outside, as long as these are the same screens
        const bool keep = changed() && !m_busy && !m_left && names(now) == names(m_now);
        m_now = now;
        if (!keep)
            m_wanted = now;
        m_known = true;
        Q_EMIT listChanged();
    }
    if (line.contains("asking"_L1)) {
        m_left = line["asking"_L1].toInt();
        m_second.start();
        setBusy(false);
        Q_EMIT askingChanged();
    }
    if (line.contains("settled"_L1)) {
        m_left = 0;
        m_second.stop();
        m_wanted = m_now;
        setBusy(false);
        Q_EMIT listChanged();
        Q_EMIT askingChanged();
        Q_EMIT settled(line["settled"_L1].toString() == "kept"_L1);
    }
    if (line.contains("failed"_L1)) {
        setBusy(false);
        if (!m_now.isEmpty())
            Q_EMIT failed(tr("The screens didn't take it. Nothing was changed."));
        Q_EMIT settled(false);
    }
}

void Screens::tell(const QJsonObject &line)
{
    if (m_keeper)
        m_keeper->write(QJsonDocument(line).toJson(QJsonDocument::Compact) + '\n');
}

void Screens::setBusy(bool busy)
{
    if (busy == m_busy)
        return;
    m_busy = busy;
    busy ? m_late.start() : m_late.stop();
    Q_EMIT busyChanged();
}

void Screens::apply()
{
    if (m_busy || m_left || !changed())
        return;
    setBusy(true);
    tell({{u"do"_s, u"apply"_s}, {u"screens"_s, m_wanted}});
}

void Screens::reset()
{
    m_wanted = m_now;
    Q_EMIT listChanged();
}

void Screens::keep()
{
    tell({{u"do"_s, u"keep"_s}});
}

void Screens::back()
{
    tell({{u"do"_s, u"back"_s}});
}

// --- the changes

int Screens::find(const QString &name) const
{
    for (int i = 0; i < m_wanted.size(); ++i)
        if (m_wanted[i]["name"_L1].toString() == name)
            return i;
    return -1;
}

int Screens::main() const
{
    int best = -1;
    for (int i = 0; i < m_wanted.size(); ++i)
        if (m_wanted[i]["on"_L1].toBool() && (best < 0 || m_wanted[i]["order"_L1].toInt() < m_wanted[best]["order"_L1].toInt()))
            best = i;
    return best;
}

QSizeF Screens::sizeOf(const QJsonObject &one)
{
    const QSizeF size(one["width"_L1].toDouble(), one["height"_L1].toDouble());
    const int rotation = one["rotation"_L1].toInt(1);
    const bool lies = rotation & (2 | 8 | 32 | 128); // left, right and their mirrored twins
    return (lies ? size.transposed() : size) / qMax(0.1, one["scale"_L1].toDouble(1));
}

QList<int> Screens::placed() const
{
    QList<int> out;
    for (int i = 0; i < m_wanted.size(); ++i)
        if (m_wanted[i]["on"_L1].toBool() && m_wanted[i]["mirror"_L1].toString().isEmpty())
            out << i;
    return out;
}

QList<QRectF> Screens::rects() const
{
    QList<QRectF> out;
    const auto all = placed();
    for (const int i : all) {
        const QJsonObject one = m_wanted[i].toObject();
        out << QRectF(QPointF(one["x"_L1].toDouble(), one["y"_L1].toDouble()), sizeOf(one));
    }
    return out;
}

void Screens::place(const QList<QRectF> &rects)
{
    const auto all = placed();
    for (qsizetype i = 0; i < all.size(); ++i) {
        QJsonObject one = m_wanted[all[i]].toObject();
        one["x"_L1] = int(std::lround(rects[i].x()));
        one["y"_L1] = int(std::lround(rects[i].y()));
        m_wanted[all[i]] = one;
    }
    for (int i = 0; i < m_wanted.size(); ++i) { // a mirror is where its picture comes from
        QJsonObject one = m_wanted[i].toObject();
        if (const int source = find(one["mirror"_L1].toString()); source >= 0) {
            one["x"_L1] = m_wanted[source]["x"_L1];
            one["y"_L1] = m_wanted[source]["y"_L1];
            m_wanted[i] = one;
        }
    }
    Q_EMIT listChanged();
}

void Screens::move(const QString &name, qreal x, qreal y)
{
    if (const qsizetype at = placed().indexOf(find(name)); at >= 0)
        place(Layout::moved(rects(), int(at), {x, y}));
}

void Screens::step(const QString &name, int dx, int dy)
{
    if (const qsizetype at = placed().indexOf(find(name)); at >= 0)
        place(Layout::stepped(rects(), int(at), dx, dy));
}

void Screens::set(const QString &name, const QString &what, const QVariant &value)
{
    const int i = find(name);
    if (i < 0 || m_busy || m_left)
        return;
    QJsonObject one = m_wanted[i].toObject();
    const QSizeF before = sizeOf(one);
    const auto sources = [this](const QString &of) { // nobody shows the picture of a screen that has none of its own
        for (int k = 0; k < m_wanted.size(); ++k)
            if (m_wanted[k]["mirror"_L1].toString() == of) {
                QJsonObject other = m_wanted[k].toObject();
                other["mirror"_L1] = QString();
                m_wanted[k] = other;
            }
    };
    const auto toFront = [this](int which) {
        int least = 0;
        for (const auto &other : std::as_const(m_wanted))
            least = qMin(least, other["order"_L1].toInt());
        QJsonObject first = m_wanted[which].toObject();
        first["order"_L1] = least - 1;
        m_wanted[which] = first;
    };

    if (what == "on"_L1) {
        const bool on = value.toBool();
        if (!on && std::ranges::count_if(std::as_const(m_wanted), [](const auto &other) { return other["on"_L1].toBool(); }) < 2) {
            Q_EMIT failed(tr("This is the only screen that is on."));
            Q_EMIT listChanged(); // the switch goes back
            return;
        }
        if (!on && main() == i) // somebody else is the main one, one with a picture of its own if there is one
            for (const bool own : {false, true})
                for (int k = 0; k < m_wanted.size(); ++k)
                    if (k != i && m_wanted[k]["on"_L1].toBool() && (!own || m_wanted[k]["mirror"_L1].toString().isEmpty()))
                        toFront(k);
        one["on"_L1] = on;
        one["mirror"_L1] = QString();
        if (on)
            one["order"_L1] = 1000;
        m_wanted[i] = one;
        if (!on)
            sources(name);
        else { // at the right of the others
            qreal right = 0;
            const auto all = placed();
            const auto where = rects();
            for (qsizetype k = 0; k < all.size(); ++k)
                if (all[k] != i)
                    right = qMax(right, where[k].right());
            one["x"_L1] = right;
            one["y"_L1] = 0;
            m_wanted[i] = one;
        }
        place(Layout::tidied(rects()));
        return;
    }
    if (what == "main"_L1) {
        if (one["on"_L1].toBool() && main() != i)
            toFront(i);
        Q_EMIT listChanged();
        return;
    }
    if (what == "mirror"_L1) {
        const QString source = value.toString();
        const int from = find(source);
        if (!source.isEmpty() && (from < 0 || from == i || !m_wanted[from]["on"_L1].toBool() || !m_wanted[from]["mirror"_L1].toString().isEmpty()))
            return;
        if (!source.isEmpty()) {
            sources(name);
            if (main() == i)
                toFront(from);
        }
        one = m_wanted[i].toObject();
        one["mirror"_L1] = source;
        m_wanted[i] = one;
        place(source.isEmpty() ? Layout::moved(rects(), int(placed().indexOf(i)), QPointF(1e5, 0)) : Layout::tidied(rects()));
        return;
    }

    if (what == "size"_L1) {
        const QStringList parts = value.toString().split(u'x');
        const int width = parts.value(0).toInt(), height = parts.value(1).toInt();
        double rate = 0;
        const QJsonArray modes = one["modes"_L1].toArray();
        for (const auto &mode : modes) { // as fast as now if it can, else the fastest
            if (mode["width"_L1].toInt() != width || mode["height"_L1].toInt() != height)
                continue;
            const double found = mode["rate"_L1].toDouble(), now = one["rate"_L1].toDouble();
            const auto close = [&](double r) { return std::abs(r - now) < 0.5; };
            if (rate == 0 || (close(found) && !close(rate)) || (!close(rate) && found > rate))
                rate = found;
        }
        if (rate == 0)
            return;
        one["width"_L1] = width;
        one["height"_L1] = height;
        one["rate"_L1] = rate;
    } else if (what == "rate"_L1 || what == "scale"_L1)
        one[what] = value.toDouble();
    else if (what == "rotation"_L1 || what == "vrr"_L1 || what == "profile"_L1)
        one[what] = value.toInt();
    else if (what == "hdr"_L1)
        one[what] = value.toBool();
    else
        return;
    m_wanted[i] = one;
    if (const QSizeF size = sizeOf(one); size != before && placed().contains(i)) {
        auto all = rects();
        const int at = int(placed().indexOf(i));
        all[at].setSize(before);
        place(Layout::resized(all, at, size));
        return;
    }
    Q_EMIT listChanged();
}

bool Screens::isProfile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) && file.read(40).sliced(qMin<qsizetype>(36, file.size())) == "acsp";
}

void Screens::pickProfile(const QString &name)
{
    auto *dialog = new QFileDialog(m_window, tr("Choose a color profile"), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::ExistingFile);
    dialog->setNameFilter(tr("Color profiles") + u" (*.icc *.icm *.ICC *.ICM)"_s);
    connect(dialog, &QFileDialog::fileSelected, this, [this, name](const QString &path) {
        const int i = find(name);
        if (i < 0)
            return;
        if (!isProfile(path)) {
            Q_EMIT failed(tr("This file isn't a color profile."));
            return;
        }
        QJsonObject one = m_wanted[i].toObject();
        one["profile"_L1] = 1;
        one["profileFile"_L1] = path;
        m_wanted[i] = one;
        Q_EMIT listChanged();
    });
    dialog->open();
}

QVariantList Screens::list() const
{
    QVariantList out;
    const int first = main();
    for (int i = 0; i < m_wanted.size(); ++i) {
        const QJsonObject one = m_wanted[i].toObject();
        QVariantMap map = one.toVariantMap();
        const QSizeF size = sizeOf(one);
        map[u"main"_s] = i == first;
        map[u"wide"_s] = size.width();
        map[u"high"_s] = size.height();
        map[u"number"_s] = i + 1;
        const QString name = one["name"_L1].toString(), about = one["about"_L1].toString();
        map[u"title"_s] = one["builtIn"_L1].toBool() ? tr("Built-in screen") : about.isEmpty() ? name : about;
        out << map;
    }
    return out;
}

// --- Night Light, of KWin

static const QString KWin = u"org.kde.KWin"_s, NightPath = u"/org/kde/KWin/NightLight"_s, NightName = u"org.kde.KWin.NightLight"_s;

void Screens::readNight()
{
    auto message = QDBusMessage::createMethodCall(KWin, NightPath, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    message << NightName;
    message.setAutoStartService(false);
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, 3000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        call->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *call;
        const QVariantMap now = reply.isError() ? QVariantMap() : reply.value();
        m_canNight = now.value(u"available"_s).toBool();
        m_night = now.value(u"enabled"_s).toBool();
        Q_EMIT nightChanged();
    });
}

void Screens::setNight(bool on)
{
    KConfig config(u"kwinrc"_s);
    KConfigGroup group = config.group(u"NightColor"_s);
    group.writeEntry("Active", on, KConfig::Notify);
    group.sync();
    m_night = on;
    Q_EMIT nightChanged();
}
