#pragma once

#include <QGraphicsLineItem>
#include <QGraphicsView>
#include "IGraphicsItem.hpp"

class CollisionObject;
class Model;
class ISyncPropertiesToTree;
class GridSnapSettings;
class IGridPointSnapper;

class ResizeableArrowItem final : public IGraphicsItem, public QGraphicsLineItem
{
public:
    ResizeableArrowItem(QGraphicsView* pView, CollisionObject* pLine, Model& model, ISyncPropertiesToTree& propSyncer, int transparency, GridSnapSettings& snapSettings, IGridPointSnapper& snapper);
    enum { Type = UserType + 2 };
    int type() const override { return Type; }
    CollisionObject* GetCollisionItem() const
    {
        return mLine;
    }

    // Takes the geometry from the model (and tells the property tree). The only way an item's
    // line changes; the scene calls it when the model says the line changed.
    void SyncFromModel();

    // For the property commands, which write a field into the model directly: restores the
    // model's invariants for the line (so a typed out-of-range value is clamped) and then takes
    // the geometry from it. Goes when they become transactions (stage 4).
    void SyncInternalObject() override;

    void Visit(IReflector& f) override;

protected:
    void hoverLeaveEvent( QGraphicsSceneHoverEvent* aEvent ) override;
    void hoverMoveEvent( QGraphicsSceneHoverEvent* aEvent ) override;
    void mousePressEvent( QGraphicsSceneMouseEvent* aEvent ) override;
    void mouseMoveEvent( QGraphicsSceneMouseEvent* aEvent ) override;
    void mouseReleaseEvent( QGraphicsSceneMouseEvent* aEvent ) override;
    void paint( QPainter* aPainter, const QStyleOptionGraphicsItem* aOption, QWidget* aWidget = nullptr ) override;
    QPainterPath shape() const override;
    QRectF boundingRect() const override;
private:
    void Init();
    void CalcWhichEndOfLineClicked( QPointF aPos, Qt::KeyboardModifiers aMods );
    void SetViewCursor(Qt::CursorShape cursor);
    void ReadGeometry();
private:
    // For knowing which end to anchor line if required.
    enum eLinePoints
    {
        eLinePoints_None,
        eLinePoints_P1,
        eLinePoints_P2
    };
    eLinePoints m_endOfLineClicked = eLinePoints_None;
    QPointF m_AnchorPoint;
    QLineF m_MouseDownLine;
    bool m_MouseIsDown = false;
    QGraphicsView* mView = nullptr;
    CollisionObject* mLine = nullptr;
    Model& mModel;
    // The bounding box of the line when the button went down.
    int mPressLeft = 0;
    int mPressTop = 0;
    ISyncPropertiesToTree& mPropSyncer;

    GridSnapSettings& mSnapSettings;
    IGridPointSnapper& mSnapper;
};
