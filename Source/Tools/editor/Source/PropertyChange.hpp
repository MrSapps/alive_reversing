#pragma once

#include <QString>

// What a property edit changed, for its history text: "Change property <name> from <from> to <to>".
// The values are written the way the property type shows them, and `to` is the value after the
// model has had its say (a position is kept inside the map).
struct PropertyChange final
{
    QString mName;
    QString mFrom;
    QString mTo;

    QString Text() const
    {
        return QString("Change property %1 from %2 to %3").arg(mName, mFrom, mTo);
    }
};
