#pragma once

#include <QGraphicsItem>

// What the scene's items have in common.
class IGraphicsItem
{
public:
    virtual ~IGraphicsItem() { }

    static void SetTransparency(QGraphicsItem* pItem, int transparency)
    {
        qreal v = static_cast<qreal>(transparency) / 100.0; // 10-100 -> 0.1 -> 1.0
        pItem->setOpacity(v);
    }
};
