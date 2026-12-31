// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The rows of a list that is read anew all the time: each stays the same item, or it would lose the keyboard and a click halfway.
Repeater {
    id: rows
    property var all: []
    property string key: "name" // what tells one from another
    property var now: ({}) // what is known of each
    model: ListModel { id: keys }
    onAllChanged: {
        const next = {};
        for (const one of all)
            next[one[key]] = one;
        for (let i = keys.count - 1; i >= 0; i--)
            if (!(keys.get(i).which in next))
                keys.remove(i);
        now = Object.assign({}, now, next); // a row on its way out still looks at its own
        all.forEach((one, i) => {
            let at = i;
            while (at < keys.count && keys.get(at).which !== one[key])
                at++;
            if (at >= keys.count)
                keys.insert(i, { which: one[key] });
            else if (at !== i)
                keys.move(at, i, 1);
        });
        now = next;
    }
}
