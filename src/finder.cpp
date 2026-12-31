// SPDX-License-Identifier: GPL-3.0-or-later
#include "finder.h"

#include <QCoreApplication>
#include <QProcess>
#include <algorithm>

using namespace Qt::StringLiterals;

Finder::Finder()
    : m_catalog(Catalog::platform())
{
}

QList<Found> Finder::match(const QString &words, int most) const
{
    QList<Found> out;
    const auto hits = m_catalog.find(words);
    for (const Hit &hit : hits) {
        if (hit.score < 50 || out.size() == most) // what is only in a description is for the window
            break;
        if (hit.page->id == Catalog::Tablet && !Catalog::hasTablet())
            continue;
        const QString path = m_catalog.path(*hit.page);
        out << Found{.id = hit.page->id, .title = hit.page->name, .subtitle = path.isEmpty() ? hit.page->about : path, .close = Catalog::fold(hit.page->name).startsWith(Catalog::fold(words))};
    }
    std::ranges::stable_partition(out, &Found::close);
    return out;
}

void Finder::run(const QString &id, const QString &, const QString &token)
{
    if (!m_catalog.page(id))
        return;
    QProcess app; // the window that runs takes the page, or this one stays
    app.setProgram(QCoreApplication::applicationFilePath());
    app.setArguments({id});
    if (!token.isEmpty()) {
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert(u"XDG_ACTIVATION_TOKEN"_s, token);
        app.setProcessEnvironment(environment);
    }
    app.startDetached();
}
