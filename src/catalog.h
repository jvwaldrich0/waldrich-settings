// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <KPluginMetaData>
#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QStringList>

// Every page there is: the ones of this app and the modules of Plasma, in the groups of System Settings.
// Only what the files say is read, no module is loaded, so that the search of the desktop can use it too.
struct Page {
    QString id, name, about, icon;
    QString group; // the closest one, "" for a page of this app
    double weight = 100;
    KPluginMetaData module = {}; // not valid for a page of this app
    bool asks = false; // only the module itself knows if it is of use on this computer
    // for the search, folded and in every language there is
    QStringList names = {}, words = {}, common = {}; // common: the words of this app, what people really type
    QString text = {};
};

struct Group {
    QString id, name, icon, parent;
    double weight = 100;
};

struct Hit {
    const Page *page;
    int score;
};

class Catalog
{
    Q_DECLARE_TR_FUNCTIONS(Catalog)

public:
    // The platform is the one of Qt: "wayland" or "xcb". Some modules are only for one of them.
    explicit Catalog(const QString &platform);

    const QList<Page> &pages() const { return m_pages; }
    const Page *page(const QString &id) const;
    const Group *group(const QString &id) const;
    QList<const Group *> roots() const; // those with pages, in order
    QList<const Group *> parts(const QString &root) const; // the root itself first, then what is below it
    QString root(const QString &group) const;
    QList<const Page *> in(const QString &group) const; // directly
    QString path(const Page &page) const; // "Appearance › Colors"
    QString resolve(const QString &asked) const; // the id of a page or a root group, from "kscreen" or "kcm_kscreen.desktop"; "" if there is none
    QList<Hit> find(const QString &words) const; // the best first

    static QString platform(); // from the environment, for a program without a screen
    static QString fold(const QString &text); // without accents and capitals
    static bool hasTablet(); // a graphics tablet is connected, as udev knows; for a program without a screen
    static const QString Quick, Wifi, Bluetooth, Displays, Power, Keyboard, Mouse, Tablet, Other;
    static QString devices; // where udev keeps that, for the tests

private:
    void readGroups();
    void readModules(const QString &platform);
    QList<Group> m_groups;
    QList<Page> m_pages;
};

// Other words for the same things, in English, Portuguese and Spanish. By module, folded.
const QHash<QString, QStringList> &otherWords();
