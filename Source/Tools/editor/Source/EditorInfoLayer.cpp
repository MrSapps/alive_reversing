#include "EditorInfoLayer.hpp"
#include "CameraGraphicsItem.hpp"
#include "EditorGraphicsScene.hpp"
#include "ResizeableArrowItem.hpp"
#include "ResizeableRectItem.hpp"
#include <QPainter>
#include <QStyleOptionGraphicsItem>

EditorInfoLayer::EditorInfoLayer(EditorGraphicsScene* scene)
    : mScene(scene)
{
    setZValue(kZ);
    setAcceptedMouseButtons(Qt::NoButton);
}

QRectF EditorInfoLayer::boundingRect() const
{
    return mScene->sceneRect();
}

void EditorInfoLayer::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget*)
{
    if (!mScene->LayersShown())
    {
        return;
    }
    const QRectF exposed = option->exposedRect;
    const QList<QGraphicsItem*> items = mScene->items(exposed, Qt::IntersectsItemBoundingRect, Qt::AscendingOrder);
    for (QGraphicsItem* item : items)
    {
        if (!item->isVisible())
        {
            continue;
        }
        painter->save();
        painter->setTransform(item->sceneTransform(), true);
        if (auto* camera = qgraphicsitem_cast<CameraGraphicsItem*>(item))
        {
            QStyleOptionGraphicsItem o;
            o.exposedRect = camera->mapRectFromScene(exposed);
            camera->PaintInfo(painter, &o);
        }
        else if (auto* rect = qgraphicsitem_cast<ResizeableRectItem*>(item))
        {
            rect->PaintOutline(painter);
        }
        else if (auto* arrow = qgraphicsitem_cast<ResizeableArrowItem*>(item))
        {
            QStyleOptionGraphicsItem o;
            o.exposedRect = arrow->mapRectFromScene(exposed);
            arrow->paint(painter, &o, nullptr);
        }
        painter->restore();
    }
}
