// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "answers.h"
#include "catalog.h"

// The pages, for the search of the desktop
class Finder : public Source
{
public:
    Finder();
    QList<Found> match(const QString &words, int most) const override;
    void run(const QString &id, const QString &action, const QString &token) override;

private:
    const Catalog m_catalog;
};
