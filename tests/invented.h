// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "lab.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

// Three invented screens, for the backend of KScreen that is there for tests: one built in, one big, one that is off.
inline void inventScreens(const Lab &lab)
{
    const auto size = [](int w, int h) { return QJsonObject{{QStringLiteral("width"), w}, {QStringLiteral("height"), h}}; };
    const auto mode = [&](const char *id, int w, int h, double rate) {
        return QJsonObject{{QStringLiteral("id"), QLatin1StringView(id)}, {QStringLiteral("name"), QLatin1StringView(id)}, {QStringLiteral("size"), size(w, h)}, {QStringLiteral("refreshRate"), rate}};
    };
    const auto screen = [&](int id, const char *name, const char *type, bool on, int x, int w, int h, const char *now, const QJsonArray &modes) {
        return QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("name"), QLatin1StringView(name)}, {QStringLiteral("type"), QLatin1StringView(type)}, {QStringLiteral("connected"), true}, {QStringLiteral("enabled"), on},
            {QStringLiteral("priority"), on ? id : 0}, {QStringLiteral("pos"), QJsonObject{{QStringLiteral("x"), x}, {QStringLiteral("y"), 0}}}, {QStringLiteral("size"), size(w, h)}, {QStringLiteral("rotation"), 1}, {QStringLiteral("scale"), 1},
            {QStringLiteral("currentModeId"), QLatin1StringView(now)}, {QStringLiteral("preferredModes"), QJsonArray{QLatin1StringView(now)}}, {QStringLiteral("modes"), modes}};
    };
    const QJsonObject all{{QStringLiteral("screen"), QJsonObject{{QStringLiteral("id"), 1}, {QStringLiteral("minSize"), size(1, 1)}, {QStringLiteral("maxSize"), size(32000, 32000)}, {QStringLiteral("currentSize"), size(4480, 1440)}, {QStringLiteral("maxActiveOutputsCount"), 3}}},
        {QStringLiteral("outputs"),
            QJsonArray{screen(1, "eDP-1", "Panel", true, 0, 1920, 1080, "a", {mode("a", 1920, 1080, 60), mode("b", 1280, 720, 60)}),
                screen(2, "DP-2", "DisplayPort", true, 1920, 2560, 1440, "d", {mode("c", 2560, 1440, 144), mode("d", 2560, 1440, 60), mode("e", 1920, 1080, 120), mode("f", 1920, 1080, 60)}),
                screen(3, "HDMI-3", "HDMI", false, 0, 1920, 1080, "g", {mode("g", 1920, 1080, 60)})}}};
    lab.write(QStringLiteral("screens.json"), QJsonDocument(all).toJson());
    qputenv("KSCREEN_BACKEND", "Fake");
    qputenv("KSCREEN_BACKEND_INPROCESS", "1");
    qputenv("TEST_DATA", lab.path(QStringLiteral("screens.json")).toUtf8());
}
