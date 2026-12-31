// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <KScreen/Config>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <chrono>
#include <functional>

// waldrich-settings --screens: reads and changes the screens for the window, as a program of its own. When a change needs
// a yes and none comes in time, it goes back; also when the window crashed or was closed, because then its input ends.
// It speaks lines of JSON. In: {"do": "apply", "screens": […]}, {"do": "keep"}, {"do": "back"}.
// Out: {"screens": […]} after every change by anybody, {"asking": seconds}, {"settled": "kept" or "back"}, {"failed": text}.
class Keeper : public QObject
{
    Q_OBJECT

public:
    explicit Keeper(std::chrono::milliseconds patience);
    static int run(int argc, char **argv);

    static QJsonArray describe(const KScreen::ConfigPtr &config);
    static bool risky(const QJsonArray &before, const QJsonArray &after); // it could leave somebody without a picture

private:
    void read();
    void heard(const QJsonObject &line);
    void apply(const QJsonArray &wanted);
    void back(const std::function<void()> &then);
    void set(const QJsonArray &wanted, const std::function<void(const QString &error)> &then);
    void end();
    static void say(const QJsonObject &line);

    KScreen::ConfigPtr m_config;
    QByteArray m_input;
    QJsonArray m_before; // while it asks
    const std::chrono::milliseconds m_patience;
    QTimer m_wait;
    bool m_busy = false, m_over = false;
};
